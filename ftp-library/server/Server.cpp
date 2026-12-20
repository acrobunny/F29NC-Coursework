/***************************************************************************
*
* File: Server.cpp
* Author: Ewan Begg
* Description: The FTP server the device application runs.
*
***************************************************************************/

#include "Server.hpp"

#include <stdexcept>
#include <utility>

#include <boost/asio/ip/address.hpp>
#include <boost/asio/post.hpp>

#include "Session.hpp"

namespace FTP::Server
{
    using boost::asio::ip::tcp;

    Server::Server(ServerSettings settingsIn, SessionCompleteCallback onSessionCompleteIn)
        : settings(std::move(settingsIn)),
          rootDirectory(settings.rootDirectory),
          onSessionComplete(std::move(onSessionCompleteIn))
    {
        if (!onSessionComplete)
        {
            throw std::invalid_argument("Server: the session complete callback is empty");
        }
    }

    Server::~Server()
    {
        /* A destructor must not throw. stop() can only throw if the thread
           cannot be joined. */
        try
        {
            stop();
        }
        catch (...) // NOLINT(bugprone-empty-catch): nothing can be done about a failed join while destroying
        {
        }
    }

    Core::Result<void> Server::start()
    {
        Core::Result<void> outcome;

        if (running)
        {
            outcome = Core::Error{Core::ErrorCode::Busy, "Server is already running"};
        }
        else
        {
            boost::system::error_code errorCode;
            const boost::asio::ip::address address = boost::asio::ip::make_address(settings.address, errorCode);
            const tcp::endpoint endpoint(address, settings.port);
            tcp::acceptor acceptor(ioContext);

            /* Each step only runs if every step before it worked */
            if (!errorCode)
            {
                acceptor.open(endpoint.protocol(), errorCode);
            }
            if (!errorCode)
            {
                /* Lets the server restart straight away after a stop, while old
                   connections are still closing; a port another program is
                   listening on is still refused */
                acceptor.set_option(tcp::acceptor::reuse_address(true), errorCode);
            }
            if (!errorCode)
            {
                acceptor.bind(endpoint, errorCode);
            }
            if (!errorCode)
            {
                acceptor.listen(boost::asio::socket_base::max_listen_connections, errorCode);
            }

            const std::uint16_t boundPort = errorCode ? 0 : acceptor.local_endpoint(errorCode).port();

            if (errorCode)
            {
                outcome = Core::Error{Core::ErrorCode::SocketError,
                                      "Cannot listen on " + settings.address + ":" + std::to_string(settings.port)
                                      + ": " + errorCode.message()};
            }
            else
            {
                listeningPort = boundPort;
                controlAcceptor.emplace(std::move(acceptor));
                running = true;
                worker = std::thread([this]()
                {
                    serveClients();
                });
            }
        }

        return outcome;
    }

    void Server::stop()
    {
        if (worker.get_id() == std::this_thread::get_id())
        {
            /* Called from the session callback, on the worker thread itself. A
               thread cannot join itself, so just ask the worker to finish: it
               leaves its loop once the callback returns. The listener is closed
               when stop() is next called from another thread, or on destruction. */
            running = false;
        }
        else if (worker.joinable())
        {
            running = false;

            /*
             * The worker owns the sockets, so the shutdown is posted to run on
             * the worker thread: end the session in progress, close the
             * listener, and stop the io_context so a data transfer in
             * progress is interrupted too.
             */
            boost::asio::post(ioContext, [this]()
            {
                if (activeSession != nullptr)
                {
                    activeSession->stop();
                }

                if (controlAcceptor.has_value())
                {
                    boost::system::error_code ignored;
                    controlAcceptor->close(ignored);
                }

                ioContext.stop();
            });

            worker.join();
        }

        /* Tidy up once the worker has finished */
        if (!worker.joinable())
        {
            /* If the worker finished before the posted shutdown ran, run it now
               so it is not left queued for the next start() */
            ioContext.restart();
            ioContext.poll();

            controlAcceptor.reset();
            listeningPort = 0;
            running = false;
        }
    }

    bool Server::isRunning() const
    {
        return running;
    }

    std::uint16_t Server::port() const
    {
        return listeningPort;
    }

    void Server::serveClients()
    {
        /* start() always opens the listener before starting this thread */
        bool keepServing = controlAcceptor.has_value();

        while (keepServing && running)
        {
            tcp::socket clientSocket(ioContext);
            std::optional<boost::system::error_code> accepted;

            /* Wait for a client until stop() closes the listener */
            ioContext.restart();
            controlAcceptor.value().async_accept(clientSocket,
            [&accepted](const boost::system::error_code& errorCode)
            {
                accepted = errorCode;
            });
            ioContext.run();

            if (!accepted.has_value())
            {
                /* stop() halted the io_context before the accept's handler ran.
                   The listener is closed by then, so the handler runs straight away. */
                ioContext.restart();
                ioContext.run();
            }

            if (accepted.value_or(boost::asio::error::operation_aborted))
            {
                /* The listener was closed by stop(), or has failed */
                keepServing = false;
            }
            else
            {
                Session session(ioContext, std::move(clientSocket), rootDirectory, settings.timeouts);

                activeSession = &session;
                const Core::Result<SessionReport> result = session.run();
                activeSession = nullptr;

                /* Only a session that ended with QUIT is reported */
                if (result.ok() && running)
                {
                    onSessionComplete(result.value());
                }
            }
        }
    }
} // namespace FTP::Server