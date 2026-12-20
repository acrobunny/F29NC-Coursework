/***************************************************************************
*
* File: TestServer.cpp
* Author: Ewan Begg
* Description: Acceptance tests for the Server API: starting, stopping and
*              reporting completed sessions.
*
***************************************************************************/

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <stdexcept>
#include <string>
#include <vector>

#include "CoreTestSupport.hpp"
#include "Server.hpp"
#include "ServerTestSupport.hpp"

using namespace FTP;
using namespace FTP::Server;
using namespace CoreTestSupport;
using ServerTestSupport::ReportCollector;
using ServerTestSupport::TestClient;

namespace
{
    /** Settings for a server on 127.0.0.1, on a port the OS chooses. */
    ServerSettings settingsFor(const std::filesystem::path& rootDirectory)
    {
        ServerSettings settings;
        settings.address = "127.0.0.1";
        settings.port = 0;
        settings.rootDirectory = rootDirectory;
        return settings;
    }

    /** A started server and the reports it has given. */
    struct RunningServer
    {
        TemporaryFolder folder;
        ReportCollector collector;
        FTP::Server::Server server{settingsFor(folder.path), collector.callback()};

        RunningServer()
        {
            ServerTestSupport::mustSucceed(server.start());
        }
    };
} // namespace

SCENARIO("Starting and stopping the server", "[server][api]")
{
    GIVEN("settings with an existing root directory and port 0")
    {
        TemporaryFolder folder;
        ReportCollector collector;
        FTP::Server::Server server(settingsFor(folder.path), collector.callback());

        WHEN("the server is started")
        {
            const auto started = std::chrono::steady_clock::now();
            const Core::Result<void> result = server.start();
            const auto waited = std::chrono::steady_clock::now() - started;

            THEN("start returns straight away, the server is running and reports the port it chose")
            {
                REQUIRE(result.ok());
                CHECK(waited < std::chrono::seconds(1));
                CHECK(server.isRunning());
                CHECK(server.port() != 0);
                CHECK(ServerTestSupport::serverAnswersOn(server.port()));
            }
        }

        WHEN("the server is started twice")
        {
            ServerTestSupport::mustSucceed(server.start());
            const Core::Result<void> second = server.start();

            THEN("the second start fails with Busy")
            {
                REQUIRE_FALSE(second.ok());
                CHECK(second.error().code == Core::ErrorCode::Busy);
            }
        }

        WHEN("a running server is stopped")
        {
            ServerTestSupport::mustSucceed(server.start());
            const std::uint16_t port = server.port();
            server.stop();

            THEN("it is no longer running and new clients cannot connect")
            {
                CHECK_FALSE(server.isRunning());
                CHECK_FALSE(ServerTestSupport::serverAnswersOn(port));
            }
        }
    }

    GIVEN("settings whose root directory does not exist")
    {
        TemporaryFolder folder;
        ReportCollector collector;

        WHEN("a server is created")
        {
            THEN("construction is rejected as invalid")
            {
                CHECK_THROWS_AS(FTP::Server::Server(settingsFor(folder.path / "missing"), collector.callback()),
                                std::invalid_argument);
            }
        }
    }

    GIVEN("a port that is already in use")
    {
        TemporaryFolder folder;
        ReportCollector collector;
        boost::asio::io_context otherContext;
        boost::asio::ip::tcp::acceptor otherListener(otherContext,
            boost::asio::ip::tcp::endpoint(boost::asio::ip::make_address("127.0.0.1"), 0), false);

        ServerSettings settings = settingsFor(folder.path);
        settings.port = otherListener.local_endpoint().port();
        FTP::Server::Server server(settings, collector.callback());

        WHEN("the server is started on it")
        {
            const Core::Result<void> result = server.start();

            THEN("start fails with SocketError")
            {
                REQUIRE_FALSE(result.ok());
                CHECK(result.error().code == Core::ErrorCode::SocketError);
            }
        }
    }
}

SCENARIO("Reporting a completed session", "[server][api]")
{
    GIVEN("a running server and a connected client")
    {
        RunningServer running;
        TestClient client(running.server.port());
        client.readReply();

        WHEN("the client deploys two files and quits")
        {
            client.store("first.bin", "first");
            client.store("second.bin", "second");
            client.command("QUIT");
            running.collector.waitFor(1);
            running.server.stop();

            THEN("the callback is called once, listing both files and the client's address")
            {
                const auto reports = running.collector.reports();
                REQUIRE(reports.size() == 1);
                CHECK(reports[0].deployedFiles == std::vector<std::string>{"first.bin", "second.bin"});
                CHECK(reports[0].clientAddress.to_string() == "127.0.0.1");
            }
        }

        WHEN("the client deploys a file, deletes it, and quits")
        {
            client.store("file.bin", "contents");
            client.command("DELE", "file.bin");
            client.command("QUIT");
            running.collector.waitFor(1);

            THEN("the callback is called with no deployed files")
            {
                const auto reports = running.collector.reports();
                REQUIRE(reports.size() == 1);
                CHECK(reports[0].deployedFiles.empty());
            }
        }

        WHEN("the client disconnects without quitting")
        {
            client.close();

            TestClient nextClient(running.server.port());
            const Core::Reply greeting = nextClient.readReply();
            nextClient.command("QUIT");
            running.collector.waitFor(1);
            running.server.stop();

            THEN("the callback is not called and the server accepts the next client")
            {
                CHECK(greeting.code == 220);
                /* The one report is the next client's; the dropped session gave none */
                CHECK(running.collector.reports().size() == 1);
            }
        }

        WHEN("the server is stopped during the session")
        {
            const auto started = std::chrono::steady_clock::now();
            running.server.stop();
            const auto waited = std::chrono::steady_clock::now() - started;

            THEN("the callback is not called")
            {
                CHECK(running.collector.reports().empty());
                CHECK(waited < std::chrono::seconds(2));
            }
        }
    }
}