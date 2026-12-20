/***************************************************************************
*
* File: Session.hpp
* Author: Ewan Begg
* Description: One client session on the server: reads each command and
*              answers it.
*
***************************************************************************/

#ifndef FTP_SERVER_SESSION_HPP
#define FTP_SERVER_SESSION_HPP

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>

#include "Command.hpp"
#include "ControlChannel.hpp"
#include "Reply.hpp"
#include "Result.hpp"
#include "RootDirectory.hpp"
#include "ServerSettings.hpp"
#include "Timeouts.hpp"

namespace FTP::Server
{
    /**
    * @ingroup ServerSession
    * @brief Serves one client from its greeting to QUIT.
    *
    * Created by Server for each accepted connection, and used only on the
    * server's worker thread. All state that belongs to one client (the
    * passive listener, the REST offset, the files deployed so far) lives
    * here, so nothing is shared between sessions.
    */
    class Session
    {
    private:
        /** @brief Runs the session's sockets. */
        boost::asio::io_context& ioContext;

        /** @brief Address of the client, read when the session starts. */
        boost::asio::ip::address clientAddress;

        /** @brief The session's control connection. */
        Core::ControlChannel channel;

        /** @brief Where files are stored and served from. */
        const RootDirectory& rootDirectory;

        /** @brief Time limits for the data connections. */
        Core::Timeouts timeouts;

        /** @brief Listener opened by PASV, waiting for the next data connection. */
        std::optional<boost::asio::ip::tcp::acceptor> passiveAcceptor;

        /** @brief Offset set by REST; applies to the next STOR or RETR only. */
        std::uint64_t restartOffset = 0;

        /** @brief Files stored by STOR and not since deleted by DELE. */
        std::vector<std::string> deployedFiles;

        /** @brief Set when QUIT is received. */
        bool quitReceived = false;

        /** @brief Set by stop(); the session ends instead of reading the next command. */
        bool stopRequested = false;

        /**
        * @brief Run one command and choose the reply.
        *
        * @param command The parsed command.
        * @return The final reply to send.
        */
        Core::Reply handleCommand(const Core::Command& command);

        /**
        * @brief PASV: open a listener for the next data connection.
        *
        * @return 227 with "(h1,h2,h3,h4,p1,p2)", or 425.
        */
        Core::Reply handlePassive();

        /**
        * @brief STOR: receive a file into the root directory.
        *
        * Sends 150, accepts the data connection, then receives the file
        * from the REST offset (0 if none). On success the file is added to
        * the deployed files.
        *
        * @param fileName The file's name.
        * @return 226, or 425, 451, 501.
        */
        Core::Reply handleStore(const std::string& fileName);

        /**
        * @brief RETR: send a file from the root directory.
        *
        * Sends 150, accepts the data connection, then sends the file from
        * the REST offset (0 if none).
        *
        * @param fileName The file's name.
        * @return 226, or 425, 451, 501, 550.
        */
        Core::Reply handleRetrieve(const std::string& fileName);

        /**
        * @brief SIZE: report a file's size in bytes.
        *
        * @param fileName The file's name.
        * @return 213 with the size, or 501, 550.
        */
        Core::Reply handleSize(const std::string& fileName);

        /**
        * @brief REST: set where the next STOR or RETR starts.
        *
        * @param offset The offset as sent by the client.
        * @return 350, or 501 if the offset is not a whole number.
        */
        Core::Reply handleRestart(const std::string& offset);

        /**
        * @brief XCRC: report a file's CRC32.
        *
        * @param fileName The file's name.
        * @return 250 with 8 hex digits, or 501, 550.
        */
        Core::Reply handleChecksum(const std::string& fileName);

        /**
        * @brief DELE: delete a file and remove it from the deployed files.
        *
        * @param fileName The file's name.
        * @return 250, or 501, 550.
        */
        Core::Reply handleDelete(const std::string& fileName);

    public:
        /**
        * @brief Start a session on an accepted control connection.
        *
        * @param ioContextIn Runs the session's sockets.
        * @param controlSocket The accepted control connection.
        * @param rootDirectoryIn Where files are stored and served from.
        * @param timeoutsIn Time limits for every connection.
        * @throws std::invalid_argument if @p controlSocket is not open.
        */
        Session(boost::asio::io_context& ioContextIn,
                boost::asio::ip::tcp::socket controlSocket,
                const RootDirectory& rootDirectoryIn,
                Core::Timeouts timeoutsIn);

        /**
        * @brief Serve the client until it quits or disconnects.
        *
        * Sends 220, then reads and answers commands one at a time. A line
        * that is not a valid command gets 500; an unknown command gets 502.
        *
        * @return The report if the session ended with QUIT; otherwise the
        *         error that ended it (ConnectionClosed, TimedOut, ...).
        */
        Core::Result<SessionReport> run();

        /**
        * @brief End the session from outside, e.g. when the server stops.
        *
        * Closes the control connection and any passive listener, so the
        * operation in progress fails and run() returns without a report.
        * Must be called on the thread running the session: Server posts it
        * to the session's io_context.
        */
        void stop();
    };
} // namespace FTP::Server

#endif // FTP_SERVER_SESSION_HPP