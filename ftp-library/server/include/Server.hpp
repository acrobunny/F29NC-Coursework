/***************************************************************************
*
* File: Server.hpp
* Author: Ewan Begg
* Description: FTP server role. Serves files from one root directory to
*              the library's own client. No login: this is a closed system.
*
* Supported commands (RFC 959 unless noted):
*   PASV         open a passive data connection
*   STOR <name>  receive a file
*   RETR <name>  send a file
*   SIZE <name>  report a file's size (RFC 3659), used for resuming
*   REST <bytes> start the next STOR/RETR at this offset (RFC 3659)
*   XCRC <name>  report the file's CRC32 (common extension)
*   QUIT         end the session
*
***************************************************************************/

#ifndef FTP_SERVER_HPP
#define FTP_SERVER_HPP

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>

#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>

#include "Command.hpp"
#include "ControlChannel.hpp"
#include "Reply.hpp"
#include "Result.hpp"

namespace FTP_Server
{
    /**
    * @brief Accepts client connections and serves files from a root directory.
    *
    * Sessions are handled one at a time, which is enough for a device that
    * only ever talks to one client.
    */
    class Server
    {
    private:
        /** @brief Runs the server's sockets. */
        boost::asio::io_context& ioContext;

        /** @brief Listens for control connections. */
        boost::asio::ip::tcp::acceptor controlAcceptor;

        /** @brief Every file served or stored is inside this directory. */
        std::filesystem::path rootDirectory;

        /**
        * @brief State that lasts for one client session.
        */
        struct Session
        {
            /** @brief The session's control connection. */
            FTP_Core::ControlChannel channel;

            /** @brief Listener opened by PASV, waiting for the data connection. */
            std::unique_ptr<boost::asio::ip::tcp::acceptor> passiveAcceptor;

            /** @brief Offset set by REST for the next STOR or RETR. */
            std::uint64_t restartOffset = 0;

            /** @brief Set by QUIT, or when the connection is lost. */
            bool finished = false;
        };

        /**
        * @brief Run the command and return the reply to send.
        *
        * @param session The current session.
        * @param command The parsed command.
        * @return The reply for the client.
        */
        FTP_Core::Reply handleCommand(Session& session, const FTP_Core::Command& command);

        /** @brief Handle PASV. @copydetails handleCommand */
        FTP_Core::Reply handlePassive(Session& session);

        /** @brief Handle STOR and RETR. @copydetails handleCommand */
        FTP_Core::Reply handleTransfer(Session& session, const FTP_Core::Command& command);

        /** @brief Handle SIZE. @copydetails handleCommand */
        FTP_Core::Reply handleSize(const FTP_Core::Command& command);

        /** @brief Handle REST. @copydetails handleCommand */
        FTP_Core::Reply handleRestart(Session& session, const FTP_Core::Command& command);

        /** @brief Handle XCRC. @copydetails handleCommand */
        FTP_Core::Reply handleChecksum(const FTP_Core::Command& command);

        /**
        * @brief Map a file name from the client to a path inside the root.
        *
        * @param fileName The name the client sent.
        * @return The full path, or nothing if the name would escape the root.
        */
        std::optional<std::filesystem::path> resolvePath(const std::string& fileName) const;

    public:
        /**
        * @brief Create a server listening on an address and port.
        *
        * @param ioContextIn Runs the server's sockets.
        * @param address Address to listen on.
        * @param port Port to listen on, or 0 for any free port.
        * @param rootDirectoryIn Directory files are served from and stored in.
        * @throws std::invalid_argument if the root is not a directory.
        * @throws boost::system::system_error if the port cannot be opened.
        */
        Server(boost::asio::io_context& ioContextIn, const std::string& address,
               std::uint16_t port, std::filesystem::path rootDirectoryIn);

        /**
        * @brief The port the server is listening on.
        *
        * @return The port, useful when the server was created on port 0.
        */
        std::uint16_t port() const;

        /**
        * @brief Wait for one client, serve it until it quits, then return.
        *
        * @return Success, or the error that ended the session early.
        */
        FTP_Core::Result<void> serveOneSession();

        /**
        * @brief Serve clients one after another, forever.
        */
        void run();
    };
} // namespace FTP_Server

#endif // FTP_SERVER_HPP
