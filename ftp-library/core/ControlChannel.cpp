/***************************************************************************
*
* File: ControlChannel.cpp
* Author: Ewan Begg
* Description: Implementation of the FTP control channel using Boost.Asio.
*
***************************************************************************/

#include <optional>
#include <stdexcept>
#include <utility>

#include <boost/asio/buffer.hpp>
#include <boost/asio/error.hpp>
#include <boost/asio/read_until.hpp>
#include <boost/asio/write.hpp>

#include "ControlChannel.hpp"

namespace FTP_Core
{
    namespace
    {
        /* Line terminator used by every FTP control line. */
        constexpr std::string_view LINE_TERMINATOR = "\r\n";

        /*
         * Longest line accepted from the peer, terminator included.
         *
         * Stops a misbehaving peer that never sends CRLF from making the
         * receive buffer grow until the device runs out of memory.
         */
        constexpr std::size_t MAX_LINE_LENGTH = 8192;

        /*
         * Convert a Boost error into the library's Error type.
         *
         * End-of-file means the peer closed the connection. "Not found" is
         * what read_until reports when the buffer filled up without CRLF.
         */
        Error toError(const boost::system::error_code& errorCode)
        {
            ErrorCode category = ErrorCode::SocketError;

            if (errorCode == boost::asio::error::eof)
            {
                category = ErrorCode::ConnectionClosed;
            }
            else if (errorCode == boost::asio::error::not_found)
            {
                category = ErrorCode::LineTooLong;
            }

            return Error{category, errorCode.message()};
        }
    } // namespace

    ControlChannel::ControlChannel(boost::asio::ip::tcp::socket socketIn)
        : socket(std::move(socketIn)), receiveBuffer(MAX_LINE_LENGTH)
    {
        /* Giving the buffer a maximum size makes read_until fail with
           "not found" instead of growing forever when CRLF never arrives */
        if (!socket.is_open())
        {
            throw std::invalid_argument("ControlChannel requires an open socket");
        }
    }

    Result<void> ControlChannel::sendLine(std::string_view line)
    {
        std::string text(line);
        text += LINE_TERMINATOR;

        /* asio::write keeps sending until every byte has gone or an error
           occurs, so no partial-send loop is needed */
        boost::system::error_code errorCode;
        boost::asio::write(socket, boost::asio::buffer(text), errorCode);

        Result<void> result = errorCode ? Result<void>(toError(errorCode)) : Result<void>();
        return result;
    }

    Result<std::string> ControlChannel::readLine()
    {
        /* read_until reads into receiveBuffer until it holds a CRLF. It may read
           past the CRLF (the start of the next line). It returns how many bytes
           up to and including the first CRLF are buffered */
        boost::system::error_code errorCode;
        const std::size_t bytesUpToTerminator =
            boost::asio::read_until(socket, receiveBuffer, LINE_TERMINATOR, errorCode);

        std::optional<std::string> line;

        if (!errorCode)
        {
            /* Copy out the line without its CRLF, then remove only the line and
               CRLF from the buffer so the start of the next line stays for the
               next call */
            const auto bufferStart = boost::asio::buffers_begin(receiveBuffer.data());
            const std::size_t lineLength = bytesUpToTerminator - LINE_TERMINATOR.size();
            line = std::string(bufferStart, bufferStart + static_cast<std::ptrdiff_t>(lineLength));
            receiveBuffer.consume(bytesUpToTerminator);
        }

        Result<std::string> result = line.has_value()
            ? Result<std::string>(std::move(*line))
            : Result<std::string>(toError(errorCode));

        return result;
    }

    Result<Reply> ControlChannel::readReply()
    {
        ReplyParser parser;
        std::optional<Reply> reply;
        std::optional<Error> failure;

        /* ReplyParser returns nothing until the final line of a reply has been
           fed in, so keep reading lines until it does or reading fails */
        while (!reply.has_value() && !failure.has_value())
        {
            Result<std::string> line = readLine();

            if (line.ok())
            {
                reply = parser.feed(line.value());
            }
            else
            {
                failure = line.error();
            }
        }

        Result<Reply> result = reply.has_value()
            ? Result<Reply>(std::move(*reply))
            : Result<Reply>(std::move(*failure));

        return result;
    }

    Result<void> ControlChannel::sendReply(const Reply& reply)
    {
        return sendLine(formatReply(reply));
    }

    boost::asio::ip::address ControlChannel::localAddress() const
    {
        return socket.local_endpoint().address();
    }

    boost::asio::ip::address ControlChannel::remoteAddress() const
    {
        return socket.remote_endpoint().address();
    }
} // namespace FTP_Core