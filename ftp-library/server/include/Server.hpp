/***************************************************************************
*
* File: Server.hpp
* Author: Ewan Begg
* Description: The FTP server the device application runs.
*
***************************************************************************/

#ifndef FTP_SERVER_SERVER_HPP
#define FTP_SERVER_SERVER_HPP

#include <atomic>
#include <cstdint>
#include <optional>
#include <thread>

#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>

#include "Result.hpp"
#include "RootDirectory.hpp"
#include "ServerSettings.hpp"

namespace FTP::Server
{
    class Session;

    /**
    * @ingroup ServerApi
    * @brief Accepts clients and answers their requests on a worker thread.
    *
    * start() returns straight away; clients are then served on the server's
    * own worker thread, one session at a time, until stop() is called. The
    * device application is told about each completed session through the
    * SessionCompleteCallback.
    *
    * @code
    * ServerSettings settings;
    * settings.rootDirectory = "/data/incoming";
    *
    * Server server(settings, [](const SessionReport& report)
    * {
    *     // e.g. pass report.deployedFiles to the application's own queue
    * });
    *
    * FTP::Core::Result<void> started = server.start();
    * @endcode
    */
    class Server
    {
    private:
        /** @brief Settings given at construction. */
        ServerSettings settings;

        /** @brief Where files are stored and served from. */
        RootDirectory rootDirectory;

        /** @brief Called after each session that ends with QUIT. */
        SessionCompleteCallback onSessionComplete;

        /** @brief Runs the server's sockets. */
        boost::asio::io_context ioContext;

        /** @brief Listens for control connections; empty until start(). */
        std::optional<boost::asio::ip::tcp::acceptor> controlAcceptor;

        /** @brief Accepts and serves sessions one after another. */
        std::thread worker;

        /** @brief True between a successful start() and stop(). */
        std::atomic<bool> running{false};

        /** @brief The port being listened on, kept so port() can read it from any thread. */
        std::atomic<std::uint16_t> listeningPort{0};

        /** @brief The session being served; only used on the worker thread. */
        Session* activeSession = nullptr;

        /**
        * @brief The worker thread's loop: accept a client, serve it, report it.
        *
        * Runs until stop() closes the listening socket.
        */
        void serveClients();

    public:
        /**
        * @brief Create a server. Nothing is opened until start().
        *
        * @param settingsIn Address, port, root directory and timeouts.
        * @param onSessionCompleteIn Called after each session that ends with QUIT.
        * @throws std::invalid_argument if the root directory does not exist
        *         or the callback is empty.
        */
        Server(ServerSettings settingsIn, SessionCompleteCallback onSessionCompleteIn);

        /**
        * @brief Stop the server if it is still running.
        */
        ~Server();

        Server(const Server&) = delete;
        Server& operator=(const Server&) = delete;

        /**
        * @brief Open the port and start serving on the worker thread.
        *
        * Returns as soon as the port is open.
        *
        * @return Success, SocketError if the port cannot be opened, or Busy
        *         if the server is already running.
        */
        Core::Result<void> start();

        /**
        * @brief Stop accepting clients and end any session in progress.
        *
        * Blocks until the worker thread has finished. A session ended this
        * way did not end with QUIT, so no report is given for it. Safe to
        * call more than once.
        */
        void stop();

        /**
        * @brief Whether the server is running.
        *
        * @return True between a successful start() and stop().
        */
        bool isRunning() const;

        /**
        * @brief The port the server is listening on.
        *
        * Useful when ServerSettings::port was 0.
        *
        * @return The port, or 0 if the server is not running.
        */
        std::uint16_t port() const;
    };
} // namespace FTP::Server

#endif // FTP_SERVER_SERVER_HPP