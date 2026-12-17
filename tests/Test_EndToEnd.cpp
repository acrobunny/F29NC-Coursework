/***************************************************************************
*
* File: Test_EndToEnd.cpp
* Author: Ewan Begg
* Description: End-to-end tests: a real Server and Client over loopback.
*
***************************************************************************/

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <random>
#include <string>
#include <thread>

#include <boost/asio/io_context.hpp>

#include "Client.hpp"
#include "Server.hpp"

using namespace FTP_Core;

namespace
{
    /* Big enough to need several 64 KiB chunks */
    const std::string FILE_CONTENTS(200 * 1024, 'x');

    void writeFile(const std::filesystem::path& filePath, const std::string& contents)
    {
        std::ofstream(filePath, std::ios::binary) << contents;
    }

    std::string readFile(const std::filesystem::path& filePath)
    {
        std::ifstream input(filePath, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), {});
    }

    /*
     * A server running on its own thread and a client connected to it, each
     * with its own temporary folder. Everything is cleaned up at the end.
     */
    struct Session
    {
        std::filesystem::path serverFolder = std::filesystem::temp_directory_path() / ("ftp-server-" + std::to_string(std::random_device{}()));
        std::filesystem::path clientFolder = std::filesystem::temp_directory_path() / ("ftp-client-" + std::to_string(std::random_device{}()));
        boost::asio::io_context serverContext;
        boost::asio::io_context clientContext;
        std::unique_ptr<FTP_Server::Server> server;
        FTP_Client::Client client{clientContext};
        std::thread serverThread;

        Session()
        {
            std::filesystem::create_directories(serverFolder);
            std::filesystem::create_directories(clientFolder);
            server = std::make_unique<FTP_Server::Server>(serverContext, "127.0.0.1", 0, serverFolder);
            serverThread = std::thread([this]()
            {
                static_cast<void>(server->serveOneSession());
            });
            REQUIRE(client.connect("127.0.0.1", server->port()).ok());
        }

        ~Session()
        {
            static_cast<void>(client.quit());
            serverThread.join();
            std::filesystem::remove_all(serverFolder);
            std::filesystem::remove_all(clientFolder);
        }
    };
} // namespace

SCENARIO("Transferring files", "[transfer]")
{
    GIVEN("a client connected to a server")
    {
        Session session;

        WHEN("the client uploads a file")
        {
            writeFile(session.clientFolder / "firmware.bin", FILE_CONTENTS);
            const Result<void> result = session.client.upload(session.clientFolder / "firmware.bin", "firmware.bin");

            THEN("the server has an identical copy")
            {
                CHECK(result.ok());
                CHECK(readFile(session.serverFolder / "firmware.bin") == FILE_CONTENTS);
            }
        }

        WHEN("the client downloads a file")
        {
            writeFile(session.serverFolder / "log.txt", FILE_CONTENTS);
            const Result<void> result = session.client.download("log.txt", session.clientFolder / "log.txt");

            THEN("the client has an identical copy")
            {
                CHECK(result.ok());
                CHECK(readFile(session.clientFolder / "log.txt") == FILE_CONTENTS);
            }
        }

        WHEN("the client downloads a file the server does not have")
        {
            const Result<void> result = session.client.download("missing.bin", session.clientFolder / "missing.bin");

            THEN("the server's error is reported")
            {
                REQUIRE_FALSE(result.ok());
                CHECK(result.error().code == ErrorCode::RemoteError);
            }
        }
    }
}

SCENARIO("Resuming interrupted transfers", "[transfer][resume]")
{
    GIVEN("a client connected to a server")
    {
        Session session;

        WHEN("an upload resumes after the server already has the first half")
        {
            writeFile(session.clientFolder / "firmware.bin", FILE_CONTENTS);
            writeFile(session.serverFolder / "firmware.bin", FILE_CONTENTS.substr(0, FILE_CONTENTS.size() / 2));
            const Result<void> result = session.client.resumeUpload(session.clientFolder / "firmware.bin", "firmware.bin");

            THEN("the server's copy is completed")
            {
                CHECK(result.ok());
                CHECK(readFile(session.serverFolder / "firmware.bin") == FILE_CONTENTS);
            }
        }

        WHEN("a download resumes after the client already has the first half")
        {
            writeFile(session.serverFolder / "log.txt", FILE_CONTENTS);
            writeFile(session.clientFolder / "log.txt", FILE_CONTENTS.substr(0, FILE_CONTENTS.size() / 2));
            const Result<void> result = session.client.resumeDownload("log.txt", session.clientFolder / "log.txt");

            THEN("the client's copy is completed")
            {
                CHECK(result.ok());
                CHECK(readFile(session.clientFolder / "log.txt") == FILE_CONTENTS);
            }
        }

        WHEN("an upload resumes onto a corrupted partial copy")
        {
            writeFile(session.clientFolder / "firmware.bin", FILE_CONTENTS);
            writeFile(session.serverFolder / "firmware.bin", "corrupted");
            const Result<void> result = session.client.resumeUpload(session.clientFolder / "firmware.bin", "firmware.bin");

            THEN("the checksum catches it")
            {
                REQUIRE_FALSE(result.ok());
                CHECK(result.error().code == ErrorCode::ChecksumMismatch);
            }
        }
    }
}