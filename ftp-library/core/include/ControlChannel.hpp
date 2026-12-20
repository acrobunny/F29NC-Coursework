/***************************************************************************
*
* File: ControlChannel.hpp
* Author: Ewan Begg
* Description: The FTP control connection: sends and receives commands and
*              replies as CRLF-terminated lines.
*
***************************************************************************/

#ifndef FTP_CORE_CONTROL_CHANNEL_HPP
#define FTP_CORE_CONTROL_CHANNEL_HPP

#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/streambuf.hpp>

#include "Command.hpp"
#include "Reply.hpp"
#include "Result.hpp"
#include "Timeouts.hpp"

namespace FTP::Core
{
    /**
    * @ingroup CoreControlChannel
    * @brief The control connection between a client and a server.
    *
    * Used by both roles: the client sends commands and reads replies, the
    * server reads commands and sends replies. TCP delivers a stream of
    * bytes with no message boundaries, so this class splits the stream into
    * lines at each CRLF, keeping any extra bytes for the next read.
    *
    * Every read is limited by Timeouts::reply. All calls block the calling
    * thread; the client and server run them on their own worker threads.
    */
    class ControlChannel
    {
    private:
        /** @brief The connected control socket. */
        boost::asio::ip::tcp::socket socket;

        /** @brief Received bytes not yet returned as a complete line. */
        boost::asio::streambuf receiveBuffer;

        /** @brief Time limits for reads. */
        Timeouts timeouts;

    public:
        /**
        * @brief Take ownership of a connected socket.
        *
        * @param connectedSocket The connected control socket.
        * @param timeoutsIn Time limits for reads.
        * @throws std::invalid_argument if @p connectedSocket is not open.
        */
        ControlChannel(boost::asio::ip::tcp::socket connectedSocket, Timeouts timeoutsIn);

        /**
        * @brief Send a command (client side).
        *
        * @param command The command to send.
        * @return Success, or SocketError / ConnectionClosed.
        */
        Result<void> sendCommand(const Command& command);

        /**
        * @brief Read the next command (server side).
        *
        * @return The command; Malformed if the line is not a valid command;
        *         or TimedOut, ConnectionClosed, LineTooLong, SocketError.
        */
        Result<Command> readCommand();

        /**
        * @brief Send a reply (server side).
        *
        * @param reply The reply to send.
        * @return Success, or SocketError / ConnectionClosed.
        */
        Result<void> sendReply(const Reply& reply);

        /**
        * @brief Read the next complete reply, single or multi-line (client side).
        *
        * @return The reply; or TimedOut, ConnectionClosed, LineTooLong,
        *         Malformed, SocketError.
        */
        Result<Reply> readReply();

        /**
        * @brief The local address of the connection.
        *
        * The server opens passive data connections on this address, so the
        * client reaches them the same way it reached the control connection.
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

        /**
        * @brief Close the connection. Safe to call more than once.
        */
        void close();
    };
} // namespace FTP::Core

#endif // FTP_CORE_CONTROL_CHANNEL_HPP