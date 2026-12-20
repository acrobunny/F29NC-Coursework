/***************************************************************************
*
* File: TimedOperation.hpp
* Author: Ewan Begg
* Description: Internal to Core. Runs one socket operation with a time limit,
*              and converts socket errors to the library's Error type.
*
***************************************************************************/

#ifndef FTP_CORE_TIMED_OPERATION_HPP
#define FTP_CORE_TIMED_OPERATION_HPP

#include <chrono>
#include <cstddef>
#include <optional>

#include <boost/asio/error.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>

#include "Result.hpp"

namespace FTP::Core::Detail
{
    /**
    * @brief The io_context a socket was created with.
    *
    * @param socket The socket.
    * @return Its io_context.
    */
    inline boost::asio::io_context& contextOf(boost::asio::ip::tcp::socket& socket)
    {
        return static_cast<boost::asio::io_context&>(socket.get_executor().context());
    }

    /**
    * @brief Run one asynchronous socket operation, giving up after a time limit.
    *
    * Boost.Asio's blocking calls cannot time out, so the operation is started
    * in its asynchronous form and the io_context is run for at most
    * @p timeout. If it has not finished by then, it is cancelled and the
    * result is boost::asio::error::timed_out.
    *
    * The calling thread must be the only one running the socket's io_context.
    *
    * @param socket The socket the operation uses.
    * @param timeout The time limit.
    * @param startOperation Starts the operation, passing it the completion
    *        handler it is given. The handler takes (error_code, bytes).
    * @param bytesTransferred Set to the number of bytes the operation moved.
    * @return The operation's error code; empty on success.
    */
    template <typename StartOperation>
    boost::system::error_code runWithTimeout(boost::asio::ip::tcp::socket& socket,
                                             std::chrono::milliseconds timeout,
                                             StartOperation startOperation,
                                             std::size_t& bytesTransferred)
    {
        boost::asio::io_context& ioContext = contextOf(socket);
        std::optional<boost::system::error_code> outcome;
        bytesTransferred = 0;

        ioContext.restart();
        startOperation(
        [&outcome, &bytesTransferred](const boost::system::error_code& errorCode, std::size_t bytes)
        {
            outcome = errorCode;
            bytesTransferred = bytes;
        });

        /* Returns as soon as the operation completes, or when the time is up */
        ioContext.run_for(timeout);

        if (!outcome.has_value())
        {
            /* Still running: cancel it and let its handler run with operation_aborted,
               then report the timeout */
            boost::system::error_code ignored;
            socket.cancel(ignored); /* NOLINT(bugprone-unused-return-value) */
            ioContext.restart();
            ioContext.run();
            outcome = make_error_code(boost::asio::error::timed_out);
        }

        return *outcome;
    }

    /**
    * @brief Convert a socket error to the library's Error.
    *
    * @param errorCode The socket error. Must not be empty.
    * @return TimedOut, ConnectionClosed or SocketError, with the system's message.
    */
    inline Error toError(const boost::system::error_code& errorCode)
    {
        ErrorCode code = ErrorCode::SocketError;

        if (errorCode == boost::asio::error::timed_out)
        {
            code = ErrorCode::TimedOut;
        }
        else if (errorCode == boost::asio::error::eof
              || errorCode == boost::asio::error::connection_reset
              || errorCode == boost::asio::error::broken_pipe)
        {
            code = ErrorCode::ConnectionClosed;
        }

        return Error{code, errorCode.message()};
    }
} // namespace FTP::Core::Detail

#endif // FTP_CORE_TIMED_OPERATION_HPP