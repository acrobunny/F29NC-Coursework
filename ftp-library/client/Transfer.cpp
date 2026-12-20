/***************************************************************************
*
* File: Transfer.cpp
* Author: Ewan Begg
* Description: One request's FTP exchange with the server, from connecting
*              to QUIT.
*
***************************************************************************/

#include "Transfer.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <system_error>
#include <utility>

#include <boost/asio/error.hpp>

#include "Checksum.hpp"
#include "Command.hpp"
#include "Reply.hpp"

namespace FTP::Client
{
    namespace
    {
        using boost::asio::ip::tcp;

        /* The socket error as the library's Error: a timeout stays TimedOut,
           anything else (refused, unreachable, ...) is a SocketError */
        Core::Error toError(const boost::system::error_code& errorCode)
        {
            const Core::ErrorCode code = errorCode == boost::asio::error::timed_out
                                         ? Core::ErrorCode::TimedOut
                                         : Core::ErrorCode::SocketError;
            return Core::Error{code, errorCode.message()};
        }

        Core::Result<void> connectWithTimeout(tcp::socket& socket, const tcp::endpoint& endpoint,
                                              std::chrono::milliseconds timeout)
        {
            auto& ioContext = static_cast<boost::asio::io_context&>(socket.get_executor().context());
            std::optional<boost::system::error_code> outcome;

            ioContext.restart();
            socket.async_connect(endpoint,
            [&outcome](const boost::system::error_code& errorCode)
            {
                outcome = errorCode;
            });
            ioContext.run_for(timeout);

            if (!outcome.has_value())
            {
                /* Still connecting: close the socket and let the handler run before reporting the timeout */
                boost::system::error_code ignored;
                socket.close(ignored);
                ioContext.restart();
                ioContext.run();
                outcome = make_error_code(boost::asio::error::timed_out);
            }

            Core::Result<void> result;
            if (*outcome)
            {
                result = toError(*outcome);
            }
            return result;
        }

        Core::Result<Core::Reply> expectReply(Core::ControlChannel& channel, std::uint16_t expectedCode)
        {
            Core::Result<Core::Reply> reply = channel.readReply();

            if (reply.ok() && reply.value().code != expectedCode)
            {
                const Core::Reply& actual = reply.value();
                reply = Core::Error{Core::ErrorCode::RemoteError,
                                    "Expected " + std::to_string(expectedCode) + ", server replied "
                                    + std::to_string(actual.code) + " " + actual.lines.front()};
            }

            return reply;
        }

        /* Send a command and read its reply, which must be the one expected */
        Core::Result<Core::Reply> sendExpecting(Core::ControlChannel& channel, const Core::Command& command,
                                                std::uint16_t expectedCode)
        {
            Core::Result<Core::Reply> reply = Core::Error{Core::ErrorCode::SocketError, "Command not sent"};
            const Core::Result<void> sent = channel.sendCommand(command);

            if (sent.ok())
            {
                reply = expectReply(channel, expectedCode);
            }
            else
            {
                reply = sent.error();
            }

            return reply;
        }

        /* A whole-number argument, e.g. the size in a 213 reply */
        std::optional<std::uint64_t> parseNumber(const std::string& text)
        {
            std::optional<std::uint64_t> number;
            std::uint64_t parsed = 0;
            const char* const end = text.data() + text.size();
            const std::from_chars_result result = std::from_chars(text.data(), end, parsed);

            if (!text.empty() && result.ec == std::errc() && result.ptr == end)
            {
                number = parsed;
            }
            return number;
        }

        /* The endpoint in "227 Entering Passive Mode (h1,h2,h3,h4,p1,p2)" */
        std::optional<tcp::endpoint> parsePassiveReply(const std::string& text)
        {
            std::optional<tcp::endpoint> endpoint;
            const std::size_t open = text.find('(');
            const std::size_t close = text.find(')', open);

            if (open != std::string::npos && close != std::string::npos)
            {
                /* Six numbers, each 0-255, separated by commas */
                std::array<std::uint8_t, 6> numbers{};
                std::size_t found = 0;
                std::size_t position = open + 1;
                bool valid = true;

                while (valid && found < numbers.size())
                {
                    std::size_t separator = text.find(found + 1 < numbers.size() ? ',' : ')', position);
                    std::uint8_t value = 0;
                    const char* const first = text.data() + position;
                    const char* const last = text.data() + std::min(separator, close);
                    const std::from_chars_result result = std::from_chars(first, last, value);

                    valid = separator != std::string::npos && result.ec == std::errc() && result.ptr == last;
                    numbers[found] = value;
                    position = separator + 1;
                    ++found;
                }

                if (valid)
                {
                    const boost::asio::ip::address_v4 address({numbers[0], numbers[1], numbers[2], numbers[3]});
                    const auto port = static_cast<std::uint16_t>(numbers[4] * 256 + numbers[5]);
                    endpoint = tcp::endpoint(address, port);
                }
            }

            return endpoint;
        }

        /* Size of a local file if it exists; 0 if it does not */
        std::uint64_t localSizeOrZero(const std::filesystem::path& filePath)
        {
            std::error_code ignored;
            const bool exists = std::filesystem::is_regular_file(filePath, ignored);
            const Core::Result<std::uint64_t> size = exists ? Core::fileSize(filePath)
                                                            : Core::Result<std::uint64_t>(std::uint64_t{0});
            return size.ok() ? size.value() : 0;
        }
    } // namespace

    Transfer::Transfer(boost::asio::io_context& ioContextIn, const ClientSettings& settingsIn, TransferRequest requestIn)
        : ioContext(ioContextIn),
          settings(settingsIn),
          request(std::move(requestIn))
    {
    }

    TransferResult Transfer::run(const TransferProgress& onProgress)
    {
        Core::Result<void> outcome = connect();

        /* connect() only succeeds once the control channel is open */
        if (outcome.ok() && channel.has_value())
        {
            outcome = request.direction == TransferRequest::Direction::Deploy ? sendToServer(*channel, onProgress)
                                                                              : receiveFromServer(*channel, onProgress);
        }

        if (outcome.ok() && channel.has_value())
        {
            outcome = verifyChecksum(*channel);
        }

        /* QUIT ends the session cleanly, which is what makes the server report a
           deploy. After a mismatch the bad copy has already been deleted, so
           QUIT is still sent: the server then reports the session with no files. */
        const bool sendQuit = outcome.ok() || outcome.error().code == Core::ErrorCode::ChecksumMismatch;
        if (sendQuit && channel.has_value())
        {
            const Core::Result<Core::Reply> goodbye = sendExpecting(*channel, Core::Command{"QUIT", ""},
                                                                    Core::ReplyCode::Goodbye);

            /* A deploy is only reported by the server after QUIT, so a failed QUIT
               leaves it unfinished (resuming finishes it). A retrieve is already
               complete and verified, so a failed QUIT does not matter. */
            if (outcome.ok() && !goodbye.ok() && request.direction == TransferRequest::Direction::Deploy)
            {
                outcome = goodbye.error();
            }
        }

        if (channel.has_value())
        {
            channel->close();
        }

        TransferResult result{Outcome::Succeeded, std::nullopt, bytesInPlace};
        if (!outcome.ok())
        {
            result.outcome = Core::isResumable(outcome.error().code) ? Outcome::Interrupted : Outcome::Failed;
            result.error = outcome.error();
        }
        return result;
    }

    void Transfer::stop()
    {
        if (channel.has_value())
        {
            channel->close();
        }
    }

    Core::Result<void> Transfer::connect()
    {
        Core::Result<void> outcome = Core::Error{Core::ErrorCode::SocketError, "Cannot resolve host " + settings.host};

        tcp::resolver resolver(ioContext);
        boost::system::error_code resolveError;
        const tcp::resolver::results_type endpoints =
            resolver.resolve(settings.host, std::to_string(settings.port), resolveError);

        if (!resolveError)
        {
            /* A host name can have several addresses: try each until one connects */
            tcp::socket socket(ioContext);
            bool connected = false;
            auto candidate = endpoints.begin();

            while (!connected && candidate != endpoints.end())
            {
                outcome = connectWithTimeout(socket, candidate->endpoint(), settings.timeouts.connect);
                connected = outcome.ok();
                ++candidate;
            }

            if (connected)
            {
                channel.emplace(std::move(socket), settings.timeouts);
                const Core::Result<Core::Reply> greeting = expectReply(*channel, Core::ReplyCode::Ready);
                if (!greeting.ok())
                {
                    outcome = greeting.error();
                }
            }
        }

        return outcome;
    }

    Core::Result<std::uint64_t> Transfer::remoteSize(Core::ControlChannel& control)
    {
        Core::Result<std::uint64_t> size = Core::Error{Core::ErrorCode::SocketError, "SIZE not sent"};
        const Core::Result<void> sent = control.sendCommand(Core::Command{"SIZE", request.remoteName});
        const Core::Result<Core::Reply> reply = sent.ok() ? control.readReply() : Core::Result<Core::Reply>(sent.error());

        if (!reply.ok())
        {
            size = reply.error();
        }
        else if (reply.value().code == Core::ReplyCode::FileUnavailable)
        {
            /* The server does not have the file yet */
            size = std::uint64_t{0};
        }
        else if (reply.value().code != Core::ReplyCode::FileStatus)
        {
            size = Core::Error{Core::ErrorCode::RemoteError, "SIZE refused: " + reply.value().lines.front()};
        }
        else
        {
            const std::optional<std::uint64_t> parsed = parseNumber(reply.value().lines.front());
            size = parsed.has_value() ? Core::Result<std::uint64_t>(*parsed)
                                      : Core::Result<std::uint64_t>(Core::Error{Core::ErrorCode::Malformed,
                                                                                "SIZE reply is not a number"});
        }

        return size;
    }

    Core::Result<Core::DataConnection> Transfer::openDataConnection(Core::ControlChannel& control)
    {
        Core::Result<Core::DataConnection> data = Core::Error{Core::ErrorCode::Malformed, "PASV reply has no address"};
        const Core::Result<Core::Reply> reply = sendExpecting(control, Core::Command{"PASV", ""},
                                                              Core::ReplyCode::EnteringPassiveMode);

        if (!reply.ok())
        {
            data = reply.error();
        }
        else
        {
            const std::optional<tcp::endpoint> endpoint = parsePassiveReply(reply.value().lines.front());
            if (endpoint.has_value())
            {
                tcp::socket socket(ioContext);
                const Core::Result<void> connected = connectWithTimeout(socket, *endpoint, settings.timeouts.connect);
                data = connected.ok() ? Core::Result<Core::DataConnection>(Core::DataConnection(std::move(socket), settings.timeouts))
                                      : Core::Result<Core::DataConnection>(connected.error());
            }
        }

        return data;
    }

    Core::Result<void> Transfer::sendToServer(Core::ControlChannel& control, const TransferProgress& onProgress)
    {
        Core::Result<void> outcome;
        const Core::Result<std::uint64_t> localSize = Core::fileSize(request.localPath);
        std::uint64_t offset = 0;

        if (!localSize.ok())
        {
            outcome = localSize.error();
        }
        else if (request.resume)
        {
            /* Carry on from however much the server already has. If its copy is
               bigger than ours it cannot be the start of this file, so start again. */
            const Core::Result<std::uint64_t> serverSize = remoteSize(control);
            if (serverSize.ok())
            {
                offset = serverSize.value() <= localSize.value() ? serverSize.value() : 0;
            }
            else
            {
                outcome = serverSize.error();
            }
        }

        if (outcome.ok() && offset > 0)
        {
            const Core::Result<Core::Reply> restart = sendExpecting(control, Core::Command{"REST", std::to_string(offset)},
                                                                    Core::ReplyCode::RestartPending);
            if (!restart.ok())
            {
                outcome = restart.error();
            }
        }

        bytesInPlace = offset;
        std::optional<Core::DataConnection> data;

        if (outcome.ok())
        {
            Core::Result<Core::DataConnection> opened = openDataConnection(control);
            if (opened.ok())
            {
                data.emplace(std::move(opened).value());
            }
            else
            {
                outcome = opened.error();
            }
        }

        if (outcome.ok())
        {
            const Core::Result<Core::Reply> opening = sendExpecting(control, Core::Command{"STOR", request.remoteName},
                                                                    Core::ReplyCode::OpeningDataConnection);
            if (!opening.ok())
            {
                outcome = opening.error();
            }
        }

        if (outcome.ok() && data.has_value())
        {
            const std::uint64_t totalBytes = localSize.value();
            outcome = data->sendFile(request.localPath, offset,
            [this, &onProgress, totalBytes](std::uint64_t bytesSoFar)
            {
                bytesInPlace = bytesSoFar;
                if (onProgress)
                {
                    onProgress(bytesSoFar, totalBytes);
                }
            });
        }

        if (outcome.ok())
        {
            const Core::Result<Core::Reply> complete = expectReply(control, Core::ReplyCode::TransferComplete);
            if (!complete.ok())
            {
                outcome = complete.error();
            }
        }

        return outcome;
    }

    Core::Result<void> Transfer::receiveFromServer(Core::ControlChannel& control, const TransferProgress& onProgress)
    {
        Core::Result<void> outcome;
        std::uint64_t offset = 0;

        /* The server's size gives progress its total. A missing file reads as 0
           here; RETR then fails with 550, which becomes the RemoteError. */
        const Core::Result<std::uint64_t> serverSize = remoteSize(control);
        if (!serverSize.ok())
        {
            outcome = serverSize.error();
        }
        else if (request.resume)
        {
            /* Carry on from however much is already here, unless the local copy is
               bigger than the server's, in which case it cannot be the start of it */
            const std::uint64_t localSize = localSizeOrZero(request.localPath);
            offset = localSize <= serverSize.value() ? localSize : 0;
        }

        if (outcome.ok() && offset > 0)
        {
            const Core::Result<Core::Reply> restart = sendExpecting(control, Core::Command{"REST", std::to_string(offset)},
                                                                    Core::ReplyCode::RestartPending);
            if (!restart.ok())
            {
                outcome = restart.error();
            }
        }

        bytesInPlace = offset;
        std::optional<Core::DataConnection> data;

        if (outcome.ok())
        {
            Core::Result<Core::DataConnection> opened = openDataConnection(control);
            if (opened.ok())
            {
                data.emplace(std::move(opened).value());
            }
            else
            {
                outcome = opened.error();
            }
        }

        if (outcome.ok())
        {
            const Core::Result<Core::Reply> opening = sendExpecting(control, Core::Command{"RETR", request.remoteName},
                                                                    Core::ReplyCode::OpeningDataConnection);
            if (!opening.ok())
            {
                outcome = opening.error();
            }
        }

        if (outcome.ok() && data.has_value())
        {
            const std::uint64_t totalBytes = serverSize.value();
            outcome = data->receiveFile(request.localPath, offset,
            [this, &onProgress, totalBytes](std::uint64_t bytesSoFar)
            {
                bytesInPlace = bytesSoFar;
                if (onProgress)
                {
                    onProgress(bytesSoFar, totalBytes);
                }
            });
        }

        if (outcome.ok())
        {
            const Core::Result<Core::Reply> complete = expectReply(control, Core::ReplyCode::TransferComplete);
            if (!complete.ok())
            {
                outcome = complete.error();
            }
        }

        return outcome;
    }

    Core::Result<void> Transfer::verifyChecksum(Core::ControlChannel& control)
    {
        Core::Result<void> outcome;
        const Core::Result<std::uint32_t> localChecksum = Core::fileCrc32(request.localPath);
        const Core::Result<Core::Reply> reply = sendExpecting(control, Core::Command{"XCRC", request.remoteName},
                                                              Core::ReplyCode::FileActionOk);

        if (!localChecksum.ok())
        {
            outcome = localChecksum.error();
        }
        else if (!reply.ok())
        {
            outcome = reply.error();
        }
        else
        {
            const std::string localHex = Core::checksumToHex(localChecksum.value());
            const std::string& serverHex = reply.value().lines.front();

            if (localHex != serverHex)
            {
                outcome = Core::Error{Core::ErrorCode::ChecksumMismatch,
                                      "Checksum mismatch: local " + localHex + ", server " + serverHex};

                if (request.direction == TransferRequest::Direction::Deploy)
                {
                    /* Delete the bad copy before QUIT, so the server never reports it as
                       deployed. If it cannot be deleted, report that instead: run() then
                       drops the connection without QUIT, so there is still no report. */
                    const Core::Result<Core::Reply> deleted = sendExpecting(control, Core::Command{"DELE", request.remoteName},
                                                                            Core::ReplyCode::FileActionOk);
                    if (!deleted.ok())
                    {
                        outcome = deleted.error();
                    }
                }
                else
                {
                    std::error_code ignored;
                    std::filesystem::remove(request.localPath, ignored);
                }

                bytesInPlace = 0;
            }
        }

        return outcome;
    }
} // namespace FTP::Client