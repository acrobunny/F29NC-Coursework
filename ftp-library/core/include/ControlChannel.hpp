/***************************************************************************
*
* File: ControlChannel.hpp
* Author: Ewan Begg
* Description: Line-oriented FTP control connection over a Boost.Asio socket.
*
* Turns the TCP byte stream into CRLF-terminated lines. Used by both roles:
* the client sends commands and reads replies, the server reads commands
* and sends replies.
*
***************************************************************************/

#ifndef FTP_CONTROL_CHANNEL_HPP
#define FTP_CONTROL_CHANNEL_HPP

#include <string>
#include <string_view>

#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/streambuf.hpp>

#include "Reply.hpp"
#include "Result.hpp"

namespace FTP_Core
{
    /**
    * @brief Sends and receives CRLF-terminated lines over a TCP socket.
    */
    class ControlChannel
    {
    private:
        /** @brief The connected control socket. */
        boost::asio::ip::tcp::socket socket;

        /** @brief Received bytes not yet returned as a complete line. */
        boost::asio::streambuf receiveBuffer;

    public:
        /**
        * @brief Construct a channel that takes ownership of a connected socket.
        *
        * @param socketIn The connected socket. Must be open.
        * @throws std::invalid_argument if @p socketIn is not open.
        */
        explicit ControlChannel(boost::asio::ip::tcp::socket socketIn);
        
        /**
        * @brief Send one line, appending CRLF.
        *
        * @param line The line to send, without a line terminator.
        * @return Success, or an error if the socket fails.
        */
        Result<void> sendLine(std::string_view line);

        /**
        * @brief Read the next complete line, with CRLF removed.
        *
        * @return The line, or ConnectionClosed, LineTooLong or SocketError.
        */
        Result<std::string> readLine();

        /**
        * @brief Read lines until a complete reply arrives.
        *
        * @return The reply, or an error from readLine().
        */
        Result<Reply> readReply();

        /**
        * @brief Format and send a reply.
        *
        * @param reply The reply to send.
        * @return Success, or an error if the socket fails.
        */
        Result<void> sendReply(const Reply& reply);

        /**
        * @brief The address this end of the connection is bound to.
        *
        * The server opens passive data connections on the same address so
        * the client reaches them the same way it reached the control port.
        *
        * @return The local IP address.
        */
        boost::asio::ip::address localAddress() const;

        /**
        * @brief The address of the other end of the connection.
        *
        * @return The peer's IP address.
        */
        boost::asio::ip::address remoteAddress() const;
    };
} // namespace FTP_Core

#endif // FTP_CONTROL_CHANNEL_HPP