/***************************************************************************
*
* File: ControlChannel.cpp
* Author: Ewan Begg
* Description: The FTP control connection: commands and replies as
*              CRLF-terminated lines, with time limits.
*
***************************************************************************/

#include <cctype>
#include <optional>
#include <stdexcept>
#include <utility>

#include <boost/asio/buffer.hpp>
#include <boost/asio/read_until.hpp>
#include <boost/asio/write.hpp>

#include "ControlChannel.hpp"
#include "TimedOperation.hpp"

namespace FTP::Core
{
    namespace
    {
        /* Every control line ends with CRLF */
        constexpr std::string_view LINE_TERMINATOR = "\r\n";

        /* Longest line accepted, terminator included; stops a faulty peer that never
           sends CRLF from using up the device's memory */
        constexpr std::size_t MAX_LINE_LENGTH = 8192;

        /* Send one line followed by CRLF; async_write keeps going until every byte is sent */
        Result<void> sendLine(boost::asio::ip::tcp::socket& socket, std::string_view line,
                              std::chrono::milliseconds timeout)
        {
            std::string text(line);
            text += LINE_TERMINATOR;

            std::size_t bytesSent = 0;
            const boost::system::error_code errorCode = Detail::runWithTimeout(socket, timeout,
            [&socket, &text](auto handler)
            {
                boost::asio::async_write(socket, boost::asio::buffer(text), handler);
            }, bytesSent);

            Result<void> result = errorCode ? Result<void>(Detail::toError(errorCode)) : Result<void>();
            return result;
        }

        /*
         * Read one line, without its CRLF.
         *
         * async_read_until fills the buffer until it holds a CRLF; it may read
         * past it (the start of the next line). It reports how many bytes up to
         * and including the first CRLF are buffered: those, minus the CRLF, are
         * the line. consume() then removes only those bytes, so the start of the
         * next line stays buffered for the next call. The buffer's maximum size
         * makes the read fail with not_found when no CRLF arrives in time.
         */
        Result<std::string> readLine(boost::asio::ip::tcp::socket& socket, boost::asio::streambuf& buffer,
                                     std::chrono::milliseconds timeout)
        {
            std::size_t bytesUpToTerminator = 0;
            const boost::system::error_code errorCode = Detail::runWithTimeout(socket, timeout,
            [&socket, &buffer](auto handler)
            {
                boost::asio::async_read_until(socket, buffer, LINE_TERMINATOR, handler);
            }, bytesUpToTerminator);

            std::optional<Error> failure;
            std::string line;

            if (errorCode == boost::asio::error::not_found)
            {
                failure = Error{ErrorCode::LineTooLong, "no CRLF within the maximum line length"};
            }
            else if (errorCode)
            {
                failure = Detail::toError(errorCode);
            }
            else
            {
                const auto bufferStart = boost::asio::buffers_begin(buffer.data());
                const std::size_t lineLength = bytesUpToTerminator - LINE_TERMINATOR.size();
                line.assign(bufferStart, bufferStart + static_cast<std::ptrdiff_t>(lineLength));
                buffer.consume(bytesUpToTerminator);
            }

            Result<std::string> result = failure.has_value()
                ? Result<std::string>(std::move(*failure))
                : Result<std::string>(std::move(line));

            return result;
        }

        /* True if a line can begin a reply: three digits (first 1-5), then a space,
           a hyphen or nothing */
        bool startsReply(std::string_view line)
        {
            const bool hasCode = line.size() >= 3
                && line[0] >= '1' && line[0] <= '5'
                && std::isdigit(static_cast<unsigned char>(line[1])) != 0
                && std::isdigit(static_cast<unsigned char>(line[2])) != 0;

            return hasCode && (line.size() == 3 || line[3] == ' ' || line[3] == '-');
        }
    } // namespace

    ControlChannel::ControlChannel(boost::asio::ip::tcp::socket connectedSocket, Timeouts timeoutsIn)
        : socket(std::move(connectedSocket)), receiveBuffer(MAX_LINE_LENGTH), timeouts(timeoutsIn)
    {
        if (!socket.is_open())
        {
            throw std::invalid_argument("ControlChannel requires an open socket");
        }

        boost::system::error_code ignored;
        socket.set_option(boost::asio::ip::tcp::no_delay(true), ignored);
    }

    Result<void> ControlChannel::sendCommand(const Command& command)
    {
        return sendLine(socket, formatCommand(command), timeouts.reply);
    }

    Result<Command> ControlChannel::readCommand()
    {
        const Result<std::string> line = readLine(socket, receiveBuffer, timeouts.reply);
        std::optional<Error> failure;
        std::optional<Command> command;

        if (!line.ok())
        {
            failure = line.error();
        }
        else
        {
            command = parseCommand(line.value());
            if (!command.has_value())
            {
                failure = Error{ErrorCode::Malformed, "not a valid command: " + line.value()};
            }
        }

        Result<Command> result = failure.has_value()
            ? Result<Command>(std::move(*failure))
            : Result<Command>(std::move(*command));

        return result;
    }

    Result<void> ControlChannel::sendReply(const Reply& reply)
    {
        return sendLine(socket, formatReply(reply), timeouts.reply);
    }

    Result<Reply> ControlChannel::readReply()
    {
        ReplyParser parser;
        std::optional<Reply> reply;
        std::optional<Error> failure;
        bool firstLine = true;

        /* Feed lines to the parser until it returns a whole reply. The first line
           is checked separately, because the parser cannot tell a malformed line
           from the start of a multi-line reply */
        while (!reply.has_value() && !failure.has_value())
        {
            const Result<std::string> line = readLine(socket, receiveBuffer, timeouts.reply);

            if (!line.ok())
            {
                failure = line.error();
            }
            else if (firstLine && !startsReply(line.value()))
            {
                failure = Error{ErrorCode::Malformed, "not a valid reply: " + line.value()};
            }
            else
            {
                reply = parser.feed(line.value());
                firstLine = false;
            }
        }

        Result<Reply> result = reply.has_value()
            ? Result<Reply>(std::move(*reply))
            : Result<Reply>(std::move(*failure));

        return result;
    }

    boost::asio::ip::address ControlChannel::localAddress() const
    {
        return socket.local_endpoint().address();
    }

    boost::asio::ip::address ControlChannel::remoteAddress() const
    {
        return socket.remote_endpoint().address();
    }

    void ControlChannel::close()
    {
        boost::system::error_code ignored;
        socket.shutdown(boost::asio::ip::tcp::socket::shutdown_both, ignored);
        socket.close(ignored);
    }
} // namespace FTP::Core