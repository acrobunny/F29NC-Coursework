/***************************************************************************
*
* File: Session.cpp
* Author: Ewan Begg
* Description: One client session on the server: reads each command and
*              answers it.
*
***************************************************************************/

#include "Session.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <utility>

#include <boost/asio/error.hpp>

#include "Checksum.hpp"
#include "DataConnection.hpp"

namespace FTP::Server
{
    namespace
    {
        using boost::asio::ip::tcp;

        /* Read the client's address before the socket is handed to the
           ControlChannel. An error leaves the default (unspecified) address. */
        boost::asio::ip::address peerAddressOf(const tcp::socket& socket)
        {
            boost::system::error_code ignored;
            return socket.remote_endpoint(ignored).address();
        }

        /* Whether a path names an existing regular file */
        bool isExistingFile(const std::filesystem::path& filePath)
        {
            std::error_code ignored;
            return std::filesystem::is_regular_file(filePath, ignored);
        }

        /*
         * Wait for the client to open the data connection, giving up after
         * the timeout. Works like Core's runWithTimeout, but for an acceptor:
         * start the accept, run the io_context for at most the timeout, and
         * cancel the accept if it has not finished by then.
         */
        Core::Result<tcp::socket> acceptWithTimeout(tcp::acceptor& acceptor, std::chrono::milliseconds timeout)
        {
            auto& ioContext = static_cast<boost::asio::io_context&>(acceptor.get_executor().context());
            tcp::socket dataSocket(ioContext);
            std::optional<boost::system::error_code> outcome;

            ioContext.restart();
            acceptor.async_accept(dataSocket,
            [&outcome](const boost::system::error_code& errorCode)
            {
                outcome = errorCode;
            });
            ioContext.run_for(timeout);

            if (!outcome.has_value())
            {
                /* Still waiting: cancel and let the handler run before reporting the timeout */
                boost::system::error_code ignored;
                acceptor.cancel(ignored);
                ioContext.restart();
                ioContext.run();
                outcome = make_error_code(boost::asio::error::timed_out);
            }

            Core::Result<tcp::socket> result = Core::Error{Core::ErrorCode::SocketError, outcome->message()};
            if (!*outcome)
            {
                result = std::move(dataSocket);
            }
            return result;
        }

        /* "h1,h2,h3,h4,p1,p2": the address bytes, then the port as high and low byte */
        std::string formatPassiveEndpoint(const boost::asio::ip::address_v4& address, std::uint16_t port)
        {
            std::string text;
            for (const std::uint8_t addressByte : address.to_bytes())
            {
                text += std::to_string(addressByte) + ",";
            }
            text += std::to_string(port / 256) + "," + std::to_string(port % 256);
            return text;
        }
    } // namespace

    Session::Session(boost::asio::io_context& ioContextIn,
                     boost::asio::ip::tcp::socket controlSocket,
                     const RootDirectory& rootDirectoryIn,
                     Core::Timeouts timeoutsIn)
        : ioContext(ioContextIn),
          clientAddress(peerAddressOf(controlSocket)),
          channel(std::move(controlSocket), timeoutsIn),
          rootDirectory(rootDirectoryIn),
          timeouts(timeoutsIn)
    {
    }

    Core::Result<SessionReport> Session::run()
    {
        Core::Result<SessionReport> outcome = Core::Error{Core::ErrorCode::ConnectionClosed, "Session ended"};

        const Core::Result<void> greeted = channel.sendReply(Core::Reply{Core::ReplyCode::Ready, {"Ready"}});
        bool ended = !greeted.ok();
        if (ended)
        {
            outcome = greeted.error();
        }

        while (!ended)
        {
            const Core::Result<Core::Command> command = channel.readCommand();
            Core::Result<void> replied;

            if (command.ok())
            {
                replied = channel.sendReply(handleCommand(command.value()));
            }
            else if (command.error().code == Core::ErrorCode::Malformed)
            {
                /* A bad line is the client's mistake, not a broken connection: answer and carry on */
                replied = channel.sendReply(Core::Reply{Core::ReplyCode::SyntaxError, {"Not a valid command"}});
            }
            else
            {
                outcome = command.error();
                ended = true;
            }

            if (!ended && !replied.ok())
            {
                outcome = replied.error();
                ended = true;
            }

            if (!ended && quitReceived)
            {
                outcome = SessionReport{clientAddress, deployedFiles};
                ended = true;
            }

            if (!ended && stopRequested)
            {
                outcome = Core::Error{Core::ErrorCode::ConnectionClosed, "Session stopped"};
                ended = true;
            }
        }

        passiveAcceptor.reset();
        channel.close();
        return outcome;
    }

    void Session::stop()
    {
        stopRequested = true;
        channel.close();

        if (passiveAcceptor.has_value())
        {
            boost::system::error_code ignored;
            passiveAcceptor->close(ignored);
        }
    }

    Core::Reply Session::handleCommand(const Core::Command& command)
    {
        Core::Reply reply{Core::ReplyCode::NotImplemented, {"Command not supported"}};

        if (command.action == "PASV")
        {
            reply = handlePassive();
        }
        else if (command.action == "STOR")
        {
            reply = handleStore(command.argument);
        }
        else if (command.action == "RETR")
        {
            reply = handleRetrieve(command.argument);
        }
        else if (command.action == "SIZE")
        {
            reply = handleSize(command.argument);
        }
        else if (command.action == "REST")
        {
            reply = handleRestart(command.argument);
        }
        else if (command.action == "XCRC")
        {
            reply = handleChecksum(command.argument);
        }
        else if (command.action == "DELE")
        {
            reply = handleDelete(command.argument);
        }
        else if (command.action == "QUIT")
        {
            quitReceived = true;
            reply = Core::Reply{Core::ReplyCode::Goodbye, {"Goodbye"}};
        }

        return reply;
    }

    Core::Reply Session::handlePassive()
    {
        Core::Reply reply{Core::ReplyCode::CannotOpenDataConnection, {"Cannot open passive listener"}};

        /* A new PASV replaces any listener the client did not use */
        passiveAcceptor.reset();

        /* Listen on the address the client already reached us on, on any free port */
        const boost::asio::ip::address localAddress = channel.localAddress();

        if (localAddress.is_v4())
        {
            boost::asio::ip::tcp::acceptor acceptor(ioContext);
            const boost::asio::ip::tcp::endpoint endpoint(localAddress, 0);
            boost::system::error_code errorCode;

            acceptor.open(endpoint.protocol(), errorCode);
            if (!errorCode)
            {
                acceptor.bind(endpoint, errorCode);
            }
            if (!errorCode)
            {
                acceptor.listen(boost::asio::socket_base::max_listen_connections, errorCode);
            }

            const std::uint16_t port = errorCode ? 0 : acceptor.local_endpoint(errorCode).port();
            if (!errorCode)
            {
                passiveAcceptor.emplace(std::move(acceptor));
                reply = Core::Reply{Core::ReplyCode::EnteringPassiveMode,
                                    {"Entering Passive Mode (" + formatPassiveEndpoint(localAddress.to_v4(), port) + ")"}};
            }
        }

        return reply;
    }

    Core::Reply Session::handleStore(const std::string& fileName)
    {
        Core::Reply reply{Core::ReplyCode::TransferAborted, {"Transfer failed"}};
        const std::optional<std::filesystem::path> filePath = rootDirectory.resolve(fileName);

        if (!filePath.has_value())
        {
            reply = Core::Reply{Core::ReplyCode::BadArgument, {"File name not allowed"}};
        }
        else if (!passiveAcceptor.has_value())
        {
            reply = Core::Reply{Core::ReplyCode::CannotOpenDataConnection, {"Send PASV first"}};
        }
        else if (channel.sendReply(Core::Reply{Core::ReplyCode::OpeningDataConnection, {"Opening data connection"}}).ok())
        {
            Core::Result<boost::asio::ip::tcp::socket> dataSocket = acceptWithTimeout(*passiveAcceptor, timeouts.connect);

            if (!dataSocket.ok())
            {
                reply = Core::Reply{Core::ReplyCode::CannotOpenDataConnection, {"No data connection"}};
            }
            else
            {
                Core::DataConnection dataConnection(std::move(dataSocket).value(), timeouts);
                const Core::Result<void> received = dataConnection.receiveFile(*filePath, restartOffset);

                if (received.ok())
                {
                    /* A file stored twice in one session is still one deployed file */
                    if (std::find(deployedFiles.begin(), deployedFiles.end(), fileName) == deployedFiles.end())
                    {
                        deployedFiles.push_back(fileName);
                    }
                    reply = Core::Reply{Core::ReplyCode::TransferComplete, {"Transfer complete"}};
                }
            }
        }

        /* PASV and REST each apply to one transfer only */
        passiveAcceptor.reset();
        restartOffset = 0;
        return reply;
    }

    Core::Reply Session::handleRetrieve(const std::string& fileName)
    {
        Core::Reply reply{Core::ReplyCode::TransferAborted, {"Transfer failed"}};
        const std::optional<std::filesystem::path> filePath = rootDirectory.resolve(fileName);

        if (!filePath.has_value())
        {
            reply = Core::Reply{Core::ReplyCode::BadArgument, {"File name not allowed"}};
        }
        else if (!isExistingFile(*filePath))
        {
            reply = Core::Reply{Core::ReplyCode::FileUnavailable, {"No such file"}};
        }
        else if (!passiveAcceptor.has_value())
        {
            reply = Core::Reply{Core::ReplyCode::CannotOpenDataConnection, {"Send PASV first"}};
        }
        else if (channel.sendReply(Core::Reply{Core::ReplyCode::OpeningDataConnection, {"Opening data connection"}}).ok())
        {
            Core::Result<boost::asio::ip::tcp::socket> dataSocket = acceptWithTimeout(*passiveAcceptor, timeouts.connect);

            if (!dataSocket.ok())
            {
                reply = Core::Reply{Core::ReplyCode::CannotOpenDataConnection, {"No data connection"}};
            }
            else
            {
                Core::DataConnection dataConnection(std::move(dataSocket).value(), timeouts);
                if (dataConnection.sendFile(*filePath, restartOffset).ok())
                {
                    reply = Core::Reply{Core::ReplyCode::TransferComplete, {"Transfer complete"}};
                }
            }
        }

        /* PASV and REST each apply to one transfer only */
        passiveAcceptor.reset();
        restartOffset = 0;
        return reply;
    }

    Core::Reply Session::handleSize(const std::string& fileName)
    {
        Core::Reply reply{Core::ReplyCode::FileUnavailable, {"No such file"}};
        const std::optional<std::filesystem::path> filePath = rootDirectory.resolve(fileName);

        if (!filePath.has_value())
        {
            reply = Core::Reply{Core::ReplyCode::BadArgument, {"File name not allowed"}};
        }
        else if (isExistingFile(*filePath))
        {
            const Core::Result<std::uint64_t> size = Core::fileSize(*filePath);
            if (size.ok())
            {
                reply = Core::Reply{Core::ReplyCode::FileStatus, {std::to_string(size.value())}};
            }
        }

        return reply;
    }

    Core::Reply Session::handleRestart(const std::string& offset)
    {
        Core::Reply reply{Core::ReplyCode::BadArgument, {"Offset must be a whole number"}};
        std::uint64_t parsedOffset = 0;

        /* from_chars accepts digits only (no sign or spaces); the whole argument must be used */
        const char* const end = offset.data() + offset.size();
        const std::from_chars_result parsed = std::from_chars(offset.data(), end, parsedOffset);

        if (!offset.empty() && parsed.ec == std::errc() && parsed.ptr == end)
        {
            restartOffset = parsedOffset;
            reply = Core::Reply{Core::ReplyCode::RestartPending, {"Restarting at " + offset}};
        }

        return reply;
    }

    Core::Reply Session::handleChecksum(const std::string& fileName)
    {
        Core::Reply reply{Core::ReplyCode::FileUnavailable, {"No such file"}};
        const std::optional<std::filesystem::path> filePath = rootDirectory.resolve(fileName);

        if (!filePath.has_value())
        {
            reply = Core::Reply{Core::ReplyCode::BadArgument, {"File name not allowed"}};
        }
        else if (isExistingFile(*filePath))
        {
            const Core::Result<std::uint32_t> checksum = Core::fileCrc32(*filePath);
            if (checksum.ok())
            {
                reply = Core::Reply{Core::ReplyCode::FileActionOk, {Core::checksumToHex(checksum.value())}};
            }
        }

        return reply;
    }

    Core::Reply Session::handleDelete(const std::string& fileName)
    {
        Core::Reply reply{Core::ReplyCode::FileUnavailable, {"No such file"}};
        const std::optional<std::filesystem::path> filePath = rootDirectory.resolve(fileName);

        if (!filePath.has_value())
        {
            reply = Core::Reply{Core::ReplyCode::BadArgument, {"File name not allowed"}};
        }
        else if (isExistingFile(*filePath))
        {
            std::error_code errorCode;
            if (std::filesystem::remove(*filePath, errorCode))
            {
                /* A deleted file is no longer deployed, so it is left out of the report */
                deployedFiles.erase(std::remove(deployedFiles.begin(), deployedFiles.end(), fileName),
                                    deployedFiles.end());
                reply = Core::Reply{Core::ReplyCode::FileActionOk, {"Deleted"}};
            }
        }

        return reply;
    }
} // namespace FTP::Server