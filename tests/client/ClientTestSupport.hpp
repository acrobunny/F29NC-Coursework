/***************************************************************************
*
* File: ClientTestSupport.hpp
* Author: Ewan Begg
* Description: Helpers shared by the Client tests: a real server to talk
*              to, servers that misbehave, and a recorder for callbacks.
*
***************************************************************************/

#ifndef FTP_CLIENT_TEST_SUPPORT_HPP
#define FTP_CLIENT_TEST_SUPPORT_HPP

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <boost/asio/buffer.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/read.hpp>

#include "ClientSettings.hpp"
#include "ControlChannel.hpp"
#include "CoreTestSupport.hpp"
#include "Server.hpp"
#include "ServerTestSupport.hpp"

namespace ClientTestSupport
{
    using boost::asio::ip::tcp;
    using namespace FTP;

    /**
    * @brief A real server on 127.0.0.1, with its own root directory and report collector.
    */
    struct RunningServer
    {
        CoreTestSupport::TemporaryFolder rootFolder;
        ServerTestSupport::ReportCollector collector;
        FTP::Server::Server server{settings(rootFolder.path), collector.callback()};

        static FTP::Server::ServerSettings settings(const std::filesystem::path& rootDirectory)
        {
            FTP::Server::ServerSettings serverSettings;
            serverSettings.address = "127.0.0.1";
            serverSettings.port = 0;
            serverSettings.rootDirectory = rootDirectory;
            return serverSettings;
        }

        RunningServer()
        {
            ServerTestSupport::mustSucceed(server.start());
        }

        /** @brief Client settings that reach this server. */
        Client::ClientSettings clientSettings() const
        {
            Client::ClientSettings clientSettings;
            clientSettings.host = "127.0.0.1";
            clientSettings.port = server.port();
            return clientSettings;
        }
    };

    /**
    * @brief A server that accepts connections but never says anything.
    *
    * Connections wait in the listen queue, so a client connects but never
    * gets its 220 greeting.
    */
    struct SilentServer
    {
        boost::asio::io_context context;
        tcp::acceptor listener{context, tcp::endpoint(boost::asio::ip::make_address("127.0.0.1"), 0)};

        /** @brief Client settings that reach this server. */
        Client::ClientSettings clientSettings() const
        {
            Client::ClientSettings clientSettings;
            clientSettings.host = "127.0.0.1";
            clientSettings.port = listener.local_endpoint().port();
            return clientSettings;
        }
    };

    /**
    * @brief A server that accepts one deploy, reads the first part of the
    *        file, then drops both connections.
    */
    class DroppingServer
    {
    private:
        boost::asio::io_context context;
        tcp::acceptor listener{context, tcp::endpoint(boost::asio::ip::make_address("127.0.0.1"), 0)};
        std::thread thread;

        /* Plays the server's side of PASV and STOR, then hangs up mid-file */
        void serveOneDeploy()
        {
            tcp::socket controlSocket(context);
            listener.accept(controlSocket);
            Core::ControlChannel channel(std::move(controlSocket), Core::Timeouts{});

            (void)channel.sendReply(Core::Reply{220, {"Ready"}});
            (void)channel.readCommand(); /* PASV */

            tcp::acceptor passive(context, tcp::endpoint(boost::asio::ip::make_address("127.0.0.1"), 0));
            const std::uint16_t port = passive.local_endpoint().port();
            (void)channel.sendReply(Core::Reply{227, {"Entering Passive Mode (127,0,0,1," + std::to_string(port / 256)
                                                      + "," + std::to_string(port % 256) + ")"}});

            (void)channel.readCommand(); /* STOR */
            (void)channel.sendReply(Core::Reply{150, {"Opening data connection"}});

            tcp::socket data(context);
            passive.accept(data);
            std::string firstPart(1000, '\0');
            boost::system::error_code ignored;
            boost::asio::read(data, boost::asio::buffer(firstPart), ignored);

            data.close(ignored);
            channel.close();
        }

    public:
        DroppingServer()
            : thread([this]()
              {
                  serveOneDeploy();
              })
        {
        }

        ~DroppingServer()
        {
            thread.join();
        }

        DroppingServer(const DroppingServer&) = delete;
        DroppingServer& operator=(const DroppingServer&) = delete;

        /** @brief Client settings that reach this server. */
        Client::ClientSettings clientSettings() const
        {
            Client::ClientSettings clientSettings;
            clientSettings.host = "127.0.0.1";
            clientSettings.port = listener.local_endpoint().port();
            return clientSettings;
        }
    };

    /**
    * @brief Records what a request reports through its callbacks.
    */
    class RequestRecorder
    {
    private:
        std::mutex lock;
        std::condition_variable resultArrived;
        std::vector<Client::TransferResult> results;
        std::vector<std::uint64_t> progress;

    public:
        /** @brief The completion callback to give a request. */
        Client::CompletionCallback onComplete()
        {
            return [this](const Client::TransferResult& result)
            {
                const std::lock_guard<std::mutex> guard(lock);
                results.push_back(result);
                resultArrived.notify_all();
            };
        }

        /** @brief The progress callback to give a request. */
        Client::TransferProgress onProgress()
        {
            return [this](std::uint64_t bytesSoFar, std::uint64_t /*totalBytes*/)
            {
                const std::lock_guard<std::mutex> guard(lock);
                progress.push_back(bytesSoFar);
            };
        }

        /** @brief Wait up to 10 s for a result. */
        bool waitForResult()
        {
            std::unique_lock<std::mutex> guard(lock);
            return resultArrived.wait_for(guard, std::chrono::seconds(10), [this]()
            {
                return !results.empty();
            });
        }

        /** @brief The results so far. */
        std::vector<Client::TransferResult> allResults()
        {
            const std::lock_guard<std::mutex> guard(lock);
            return results;
        }

        /** @brief Each progress value reported so far. */
        std::vector<std::uint64_t> allProgress()
        {
            const std::lock_guard<std::mutex> guard(lock);
            return progress;
        }
    };
} // namespace ClientTestSupport

#endif // FTP_CLIENT_TEST_SUPPORT_HPP