/***************************************************************************
*
* File: Client.cpp
* Author: Ewan Begg
* Description: Implementation of the FTP client role.
*
***************************************************************************/

#include <array>
#include <cstdio>
#include <utility>

#include <boost/asio/connect.hpp>

#include "Client.hpp"
#include "Command.hpp"
#include "FileTransfer.hpp"

namespace FTP_Client
{
    namespace
    {
        /*
         * Read the data port out of a PASV reply.
         *
         * The reply text contains "(h1,h2,h3,h4,p1,p2)". The first four
         * numbers are the server's address; the last two are the port split
         * into bytes, so port = p1 * 256 + p2. Only the port is used: the
         * client connects to the same host it used for the control
         * connection, which also works if the server reports an address the
         * client cannot reach directly.
         */
        std::optional<std::uint16_t> parsePassivePort(const std::string& replyText)
        {
            std::optional<std::uint16_t> port;
            const std::size_t openBracket = replyText.find('(');
            std::array<unsigned int, 6> numbers{};

            if (openBracket != std::string::npos)
            {
                const int fieldsRead = std::sscanf(replyText.c_str() + openBracket, "(%u,%u,%u,%u,%u,%u)",
                                                   &numbers[0], &numbers[1], &numbers[2],
                                                   &numbers[3], &numbers[4], &numbers[5]);
                if (fieldsRead == 6 && numbers[4] < 256 && numbers[5] < 256)
                {
                    port = static_cast<std::uint16_t>(numbers[4] * 256 + numbers[5]);
                }
            }

            return port;
        }

        /* Format a CRC32 as 8 upper-case hex digits */
        std::string toHex(std::uint32_t checksum)
        {
            std::array<char, 9> hexDigits{};
            std::snprintf(hexDigits.data(), hexDigits.size(), "%08X", checksum);
            return std::string(hexDigits.data());
        }

        /* Build the error used when the server answers with the wrong code. */
        FTP_Core::Error remoteError(const FTP_Core::Reply& reply)
        {
            const std::string text = reply.lines.empty() ? std::string() : reply.lines.back();
            return FTP_Core::Error{FTP_Core::ErrorCode::RemoteError, std::to_string(reply.code) + " " + text};
        }

        /* Error returned when a command is used before connect(). */
        const FTP_Core::Error NOT_CONNECTED{FTP_Core::ErrorCode::SocketError, "not connected"};
    } // namespace

    Client::Client(boost::asio::io_context& ioContextIn)
        : ioContext(ioContextIn)
    {
    }

    FTP_Core::Result<void> Client::connect(const std::string& host, std::uint16_t port)
    {
        FTP_Core::Result<void> result;
        boost::system::error_code errorCode;
        /* The resolver turns the host text into addresses; asio::connect tries
           each in turn until one works. The server then greets with 220 */
        boost::asio::ip::tcp::resolver resolver(ioContext);
        const auto endpoints = resolver.resolve(host, std::to_string(port), errorCode);

        boost::asio::ip::tcp::socket controlSocket(ioContext);
        if (!errorCode)
        {
            boost::asio::connect(controlSocket, endpoints, errorCode);
        }

        if (errorCode)
        {
            result = FTP_Core::Error{FTP_Core::ErrorCode::SocketError, errorCode.message()};
        }
        else
        {
            channel.emplace(std::move(controlSocket));
            const FTP_Core::Result<FTP_Core::Reply> greeting = channel->readReply();

            if (!greeting.ok())
            {
                result = greeting.error();
            }
            else if (greeting.value().code != 220)
            {
                result = remoteError(greeting.value());
            }
        }

        return result;
    }

    FTP_Core::Result<void> Client::upload(const std::filesystem::path& localPath, const std::string& remoteName)
    {
        FTP_Core::Result<void> result = transfer("STOR", localPath, remoteName, 0);
        if (result.ok())
        {
            result = verifyChecksum(localPath, remoteName);
        }
        return result;
    }

    FTP_Core::Result<void> Client::resumeUpload(const std::filesystem::path& localPath,
                                                const std::string& remoteName)
    {
        /* The server's current size of the file is where the upload stopped */
        const std::uint64_t alreadySent = remoteSizeOrZero(remoteName);
        FTP_Core::Result<void> result = transfer("STOR", localPath, remoteName, alreadySent);
        if (result.ok())
        {
            result = verifyChecksum(localPath, remoteName);
        }
        return result;
    }

    FTP_Core::Result<void> Client::download(const std::string& remoteName, const std::filesystem::path& localPath)
    {
        FTP_Core::Result<void> result = transfer("RETR", localPath, remoteName, 0);
        if (result.ok())
        {
            result = verifyChecksum(localPath, remoteName);
        }
        return result;
    }

    FTP_Core::Result<void> Client::resumeDownload(const std::string& remoteName,
                                                  const std::filesystem::path& localPath)
    {
        /* The local file's current size is where the download stopped */
        const FTP_Core::Result<std::uint64_t> localSize = FTP_Core::fileSize(localPath);
        const std::uint64_t alreadyReceived = localSize.ok() ? localSize.value() : 0;

        FTP_Core::Result<void> result = transfer("RETR", localPath, remoteName, alreadyReceived);
        if (result.ok())
        {
            result = verifyChecksum(localPath, remoteName);
        }
        return result;
    }

    FTP_Core::Result<void> Client::quit()
    {
        const FTP_Core::Result<FTP_Core::Reply> reply = expectReply("QUIT", "", 221);
        FTP_Core::Result<void> result = reply.ok() ? FTP_Core::Result<void>() : FTP_Core::Result<void>(reply.error());
        return result;
    }

    FTP_Core::Result<FTP_Core::Reply> Client::sendCommand(const std::string& action, const std::string& argument)
    {
        std::optional<FTP_Core::Result<FTP_Core::Reply>> outcome;

        if (!channel.has_value())
        {
            outcome = FTP_Core::Result<FTP_Core::Reply>(NOT_CONNECTED);
        }
        else
        {
            const FTP_Core::Result<void> sent = channel->sendLine(FTP_Core::formatCommand({action, argument}));
            outcome = sent.ok() ? channel->readReply() : FTP_Core::Result<FTP_Core::Reply>(sent.error());
        }

        return std::move(*outcome);
    }

    FTP_Core::Result<FTP_Core::Reply> Client::expectReply(const std::string& action, const std::string& argument,
                                                          int expectedCode)
    {
        FTP_Core::Result<FTP_Core::Reply> reply = sendCommand(action, argument);

        if (reply.ok() && reply.value().code != expectedCode)
        {
            reply = remoteError(reply.value());
        }

        return reply;
    }

    FTP_Core::Result<boost::asio::ip::tcp::socket> Client::openDataConnection()
    {
        std::optional<FTP_Core::Error> failure;
        boost::asio::ip::tcp::socket dataSocket(ioContext);
        const FTP_Core::Result<FTP_Core::Reply> passiveReply = expectReply("PASV", "", 227);

        if (!passiveReply.ok())
        {
            failure = passiveReply.error();
        }
        else
        {
            const std::optional<std::uint16_t> dataPort = parsePassivePort(passiveReply.value().lines.back());

            if (!dataPort.has_value())
            {
                failure = FTP_Core::Error{FTP_Core::ErrorCode::Malformed, "bad PASV reply"};
            }
            else
            {
                /* Connect to the host used for the control connection, not the
                   address in the reply, which may not be reachable from here */
                boost::system::error_code errorCode;
                dataSocket.connect(boost::asio::ip::tcp::endpoint(channel->remoteAddress(), *dataPort), errorCode);
                if (errorCode)
                {
                    failure = FTP_Core::Error{FTP_Core::ErrorCode::SocketError, errorCode.message()};
                }
            }
        }

        FTP_Core::Result<boost::asio::ip::tcp::socket> result = failure.has_value()
            ? FTP_Core::Result<boost::asio::ip::tcp::socket>(std::move(*failure))
            : FTP_Core::Result<boost::asio::ip::tcp::socket>(std::move(dataSocket));

        return result;
    }

    FTP_Core::Result<void> Client::transfer(const std::string& action, const std::filesystem::path& localPath,
                                            const std::string& remoteName, std::uint64_t startOffset)
    {
        /* The exchange, in order; each step runs only if every earlier one succeeded:
           1. REST <offset>, only when resuming
           2. PASV, then connect the data socket
           3. STOR or RETR <name>
           4. Move the file over the data socket
           5. Read the final reply */
        FTP_Core::Result<void> result;

        if (startOffset > 0)
        {
            const FTP_Core::Result<FTP_Core::Reply> restart = expectReply("REST", std::to_string(startOffset), 350);
            if (!restart.ok())
            {
                result = restart.error();
            }
        }

        std::optional<boost::asio::ip::tcp::socket> dataSocket;
        if (result.ok())
        {
            FTP_Core::Result<boost::asio::ip::tcp::socket> opened = openDataConnection();
            if (opened.ok())
            {
                dataSocket.emplace(std::move(opened).value());
            }
            else
            {
                result = opened.error();
            }
        }

        if (result.ok())
        {
            const FTP_Core::Result<FTP_Core::Reply> started = expectReply(action, remoteName, 150);
            if (!started.ok())
            {
                result = started.error();
            }
        }

        if (result.ok())
        {
            result = (action == "STOR")
                ? FTP_Core::sendFile(*dataSocket, localPath, startOffset)
                : FTP_Core::receiveFile(*dataSocket, localPath, startOffset);

            /* For STOR, closing the data socket is what tells the server the file is complete */
            boost::system::error_code closeError;
            dataSocket->close(closeError);
        }

        if (result.ok())
        {
            const FTP_Core::Result<FTP_Core::Reply> finished = channel->readReply();
            if (!finished.ok())
            {
                result = finished.error();
            }
            else if (finished.value().code != 226)
            {
                result = remoteError(finished.value());
            }
        }

        return result;
    }

    FTP_Core::Result<void> Client::verifyChecksum(const std::filesystem::path& localPath,
                                                  const std::string& remoteName)
    {
        FTP_Core::Result<void> result;
        const FTP_Core::Result<std::uint32_t> localChecksum = FTP_Core::fileCrc32(localPath);
        const FTP_Core::Result<FTP_Core::Reply> remoteChecksum = expectReply("XCRC", remoteName, 250);

        if (!localChecksum.ok())
        {
            result = localChecksum.error();
        }
        else if (!remoteChecksum.ok())
        {
            result = remoteChecksum.error();
        }
        else if (remoteChecksum.value().lines.back() != toHex(localChecksum.value()))
        {
            result = FTP_Core::Error{FTP_Core::ErrorCode::ChecksumMismatch,
                                     "local " + toHex(localChecksum.value())
                                     + ", remote " + remoteChecksum.value().lines.back()};
        }

        return result;
    }

    std::uint64_t Client::remoteSizeOrZero(const std::string& remoteName)
    {
        std::uint64_t size = 0;
        const FTP_Core::Result<FTP_Core::Reply> reply = expectReply("SIZE", remoteName, 213);
        const bool isNumber = reply.ok()
            && !reply.value().lines.back().empty()
            && reply.value().lines.back().find_first_not_of("0123456789") == std::string::npos;

        if (isNumber)
        {
            size = std::stoull(reply.value().lines.back());
        }

        return size;
    }
} // namespace FTP_Client