/***************************************************************************
*
* File: Server.cpp
* Author: Ewan Begg
* Description: Implementation of the FTP server role.
*
***************************************************************************/

#include <array>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <utility>

#include "FileTransfer.hpp"
#include "Server.hpp"

namespace FTP_Server
{
    namespace
    {
        /* Build a single-line reply. */
        FTP_Core::Reply makeReply(int code, const std::string& text)
        {
            return FTP_Core::Reply{code, {text}};
        }

        /* Format a CRC32 as 8 upper-case hex digits, e.g. "1A2B3C4D". */
        std::string toHex(std::uint32_t checksum)
        {
            std::array<char, 9> hexDigits{};
            std::snprintf(hexDigits.data(), hexDigits.size(), "%08X", checksum);
            return std::string(hexDigits.data());
        }
    } // namespace

    Server::Server(boost::asio::io_context& ioContextIn, const std::string& address,
                   std::uint16_t port, std::filesystem::path rootDirectoryIn)
        : ioContext(ioContextIn),
          controlAcceptor(ioContextIn,
                          boost::asio::ip::tcp::endpoint(boost::asio::ip::make_address(address), port)),
          rootDirectory(std::move(rootDirectoryIn))
    {
        /* The acceptor's constructor (above) opens, binds and starts listening in
           one step, and sets SO_REUSEADDR so a restarted server can reuse the port */
        if (!std::filesystem::is_directory(rootDirectory))
        {
            throw std::invalid_argument("Server root is not a directory: " + rootDirectory.string());
        }
    }

    std::uint16_t Server::port() const
    {
        return controlAcceptor.local_endpoint().port();
    }

    void Server::run()
    {
        while (true)
        {
            static_cast<void>(serveOneSession());
        }
    }

    FTP_Core::Result<void> Server::serveOneSession()
    {
        boost::asio::ip::tcp::socket controlSocket(ioContext);
        boost::system::error_code acceptError;
        controlAcceptor.accept(controlSocket, acceptError);

        FTP_Core::Result<void> result;

        if (acceptError)
        {
            result = FTP_Core::Error{FTP_Core::ErrorCode::SocketError, acceptError.message()};
        }
        else
        {
            Session session{FTP_Core::ControlChannel(std::move(controlSocket)), nullptr, 0, false};
            result = session.channel.sendReply(makeReply(220, "Ready"));

            /* Session loop: read a line, parse it, run it, send the reply. Lines
               that are not valid commands get "500 Syntax error". The loop ends
               on QUIT, or when reading or sending fails (client disconnected) */
            while (result.ok() && !session.finished)
            {
                FTP_Core::Result<std::string> line = session.channel.readLine();

                if (!line.ok())
                {
                    result = line.error();
                }
                else
                {
                    const std::optional<FTP_Core::Command> command = FTP_Core::parseCommand(line.value());
                    const FTP_Core::Reply reply = command.has_value()
                        ? handleCommand(session, *command)
                        : makeReply(500, "Syntax error");
                    result = session.channel.sendReply(reply);
                }
            }
        }

        return result;
    }

    FTP_Core::Reply Server::handleCommand(Session& session, const FTP_Core::Command& command)
    {
        FTP_Core::Reply reply = makeReply(502, "Command not implemented");

        if (command.action == "PASV")
        {
            reply = handlePassive(session);
        }
        else if (command.action == "STOR" || command.action == "RETR")
        {
            reply = handleTransfer(session, command);
        }
        else if (command.action == "SIZE")
        {
            reply = handleSize(command);
        }
        else if (command.action == "REST")
        {
            reply = handleRestart(session, command);
        }
        else if (command.action == "XCRC")
        {
            reply = handleChecksum(command);
        }
        else if (command.action == "QUIT")
        {
            session.finished = true;
            reply = makeReply(221, "Goodbye");
        }

        return reply;
    }

    FTP_Core::Reply Server::handlePassive(Session& session)
    {
        FTP_Core::Reply reply = makeReply(425, "Cannot open data connection");
        boost::system::error_code errorCode;

        /* Open a new listener on any free port (0), on the same address the
           client used for the control connection */
        auto acceptor = std::make_unique<boost::asio::ip::tcp::acceptor>(ioContext);
        const boost::asio::ip::tcp::endpoint dataEndpoint(session.channel.localAddress(), 0);

        acceptor->open(dataEndpoint.protocol(), errorCode);
        if (!errorCode)
        {
            acceptor->bind(dataEndpoint, errorCode);
        }
        if (!errorCode)
        {
            acceptor->listen(boost::asio::socket_base::max_listen_connections, errorCode);
        }

        if (!errorCode && dataEndpoint.address().is_v4())
        {
            const std::array<unsigned char, 4> addressBytes = dataEndpoint.address().to_v4().to_bytes();
            const std::uint16_t dataPort = acceptor->local_endpoint().port();

            /* RFC 959 format "(h1,h2,h3,h4,p1,p2)": the four address bytes, then
               the port split into two bytes, where port = p1 * 256 + p2 */
            reply = makeReply(227, "Entering Passive Mode ("
                + std::to_string(addressBytes[0]) + "," + std::to_string(addressBytes[1]) + ","
                + std::to_string(addressBytes[2]) + "," + std::to_string(addressBytes[3]) + ","
                + std::to_string(dataPort / 256) + "," + std::to_string(dataPort % 256) + ")");

            session.passiveAcceptor = std::move(acceptor);
        }

        return reply;
    }

    FTP_Core::Reply Server::handleTransfer(Session& session, const FTP_Core::Command& command)
    {
        FTP_Core::Reply reply = makeReply(226, "Transfer complete");
        const std::optional<std::filesystem::path> filePath = resolvePath(command.argument);
        const bool isUpload = (command.action == "STOR");

        /* REST only applies to the very next transfer, so take it and clear it */
        const std::uint64_t startOffset = session.restartOffset;
        session.restartOffset = 0;

        if (!session.passiveAcceptor)
        {
            reply = makeReply(425, "Use PASV first");
        }
        else if (!filePath.has_value())
        {
            reply = makeReply(501, "Invalid file name");
        }
        else if (!isUpload && !std::filesystem::is_regular_file(*filePath))
        {
            reply = makeReply(550, "File not found");
        }
        else
        {
            /* Send 150 before accepting so the client knows the server is ready,
               then accept the data connection the client opened after PASV */
            const FTP_Core::Result<void> announced =
                session.channel.sendReply(makeReply(150, "Opening data connection"));

            boost::asio::ip::tcp::socket dataSocket(ioContext);
            boost::system::error_code acceptError;
            session.passiveAcceptor->accept(dataSocket, acceptError);

            if (!announced.ok() || acceptError)
            {
                reply = makeReply(425, "Data connection failed");
            }
            else
            {
                const FTP_Core::Result<void> transferred = isUpload
                    ? FTP_Core::receiveFile(dataSocket, *filePath, startOffset)
                    : FTP_Core::sendFile(dataSocket, *filePath, startOffset);

                if (!transferred.ok())
                {
                    reply = makeReply(451, "Transfer failed: " + transferred.error().message);
                }
            }

            /* Closing the data connection tells the client a RETR is complete */
            boost::system::error_code closeError;
            dataSocket.close(closeError);
        }

        /* Each PASV listener serves exactly one transfer */
        session.passiveAcceptor.reset();
        return reply;
    }

    FTP_Core::Reply Server::handleSize(const FTP_Core::Command& command)
    {
        FTP_Core::Reply reply = makeReply(550, "File not found");
        const std::optional<std::filesystem::path> filePath = resolvePath(command.argument);

        if (filePath.has_value())
        {
            const FTP_Core::Result<std::uint64_t> size = FTP_Core::fileSize(*filePath);
            if (size.ok())
            {
                reply = makeReply(213, std::to_string(size.value()));
            }
        }

        return reply;
    }

    FTP_Core::Reply Server::handleRestart(Session& session, const FTP_Core::Command& command)
    {
        FTP_Core::Reply reply = makeReply(501, "Invalid restart offset");
        const bool allDigits = !command.argument.empty()
            && command.argument.find_first_not_of("0123456789") == std::string::npos;

        if (allDigits)
        {
            session.restartOffset = std::stoull(command.argument);
            reply = makeReply(350, "Restarting at " + command.argument);
        }

        return reply;
    }

    FTP_Core::Reply Server::handleChecksum(const FTP_Core::Command& command)
    {
        FTP_Core::Reply reply = makeReply(550, "File not found");
        const std::optional<std::filesystem::path> filePath = resolvePath(command.argument);

        if (filePath.has_value())
        {
            const FTP_Core::Result<std::uint32_t> checksum = FTP_Core::fileCrc32(*filePath);
            if (checksum.ok())
            {
                reply = makeReply(250, toHex(checksum.value()));
            }
        }

        return reply;
    }

    std::optional<std::filesystem::path> Server::resolvePath(const std::string& fileName) const
    {
        std::optional<std::filesystem::path> resolved;
        const std::filesystem::path requested(fileName);

        /* Only plain file names are allowed: a name with directories, "..", or an
           absolute path could read or overwrite files outside the root */

        const bool isPlainName = !fileName.empty()
            && requested.filename() == requested
            && fileName != "." && fileName != "..";

        if (isPlainName)
        {
            resolved = rootDirectory / requested;
        }

        return resolved;
    }
} // namespace FTP_Server