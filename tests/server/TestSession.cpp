/***************************************************************************
*
* File: TestSession.cpp
* Author: Ewan Begg
* Description: Acceptance tests for Session: how the server answers each
*              command.
*
***************************************************************************/

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "CoreTestSupport.hpp"
#include "ServerTestSupport.hpp"
#include "Session.hpp"

using namespace FTP;
using namespace FTP::Server;
using namespace CoreTestSupport;
using ServerTestSupport::TestClient;

namespace
{
    const std::string FILE_CONTENTS = makeContents(200000);
    const std::vector<std::uint16_t> TRANSFER_REPLIES{227, 150, 226};

    /**
    * A session running on its own thread, with a test client connected to it.
    * The greeting has already been read.
    */
    struct RunningSession
    {
        TemporaryFolder folder;
        RootDirectory root{folder.path};
        SocketPair sockets;
        Session session;
        TestClient client;
        std::uint16_t greeting = 0;
        std::optional<Core::Result<SessionReport>> outcome;
        std::thread thread;

        explicit RunningSession(Core::Timeouts timeouts = {})
            : session(sockets.firstContext, std::move(sockets.first), root, timeouts),
              client(std::move(sockets.second)),
              thread([this]()
              {
                  outcome = session.run();
              })
        {
            greeting = client.readReply().code;
        }

        ~RunningSession()
        {
            client.close();
            if (thread.joinable())
            {
                thread.join();
            }
        }

        /** Wait for the session to end and return how it ended. */
        Core::Result<SessionReport> finish()
        {
            thread.join();
            return *outcome;
        }
    };
} // namespace

SCENARIO("Storing and serving files", "[server][session]")
{
    GIVEN("a session with a connected client")
    {
        RunningSession running;

        WHEN("the client connects")
        {
            THEN("the session greets it with 220")
            {
                CHECK(running.greeting == 220);
            }
        }

        WHEN("the client sends PASV, then STOR with a file")
        {
            const auto replies = running.client.store("file.bin", FILE_CONTENTS);

            THEN("the session replies 227, 150 then 226, and the stored file is identical")
            {
                CHECK(replies == TRANSFER_REPLIES);
                CHECK(readFile(running.folder.path / "file.bin") == FILE_CONTENTS);
            }
        }

        WHEN("the client sends PASV, then RETR for a file in the root directory")
        {
            writeFile(running.folder.path / "file.bin", FILE_CONTENTS);
            std::string received;
            const auto replies = running.client.retrieve("file.bin", received);

            THEN("the session replies 227, 150 then 226, and the client receives an identical file")
            {
                CHECK(replies == TRANSFER_REPLIES);
                CHECK(received == FILE_CONTENTS);
            }
        }

        WHEN("the client sends QUIT")
        {
            const Core::Reply reply = running.client.command("QUIT");
            const Core::Result<SessionReport> outcome = running.finish();

            THEN("the session replies 221 and returns a report")
            {
                CHECK(reply.code == 221);
                REQUIRE(outcome.ok());
                CHECK(outcome.value().deployedFiles.empty());
            }
        }
    }
}

SCENARIO("Resuming transfers", "[server][session][resume]")
{
    constexpr std::size_t ALREADY_SENT = 70000;

    GIVEN("a session and the first part of a file already in the root directory")
    {
        RunningSession running;
        writeFile(running.folder.path / "file.bin", FILE_CONTENTS.substr(0, ALREADY_SENT));

        WHEN("the client sends REST with that size, then STOR with the rest")
        {
            const Core::Reply restart = running.client.command("REST", std::to_string(ALREADY_SENT));
            const auto replies = running.client.store("file.bin", FILE_CONTENTS.substr(ALREADY_SENT));

            THEN("the session replies 350 and the stored file is complete")
            {
                CHECK(restart.code == 350);
                CHECK(replies == TRANSFER_REPLIES);
                CHECK(readFile(running.folder.path / "file.bin") == FILE_CONTENTS);
            }
        }
    }

    GIVEN("a session and a whole file in the root directory")
    {
        RunningSession running;
        writeFile(running.folder.path / "file.bin", FILE_CONTENTS);

        WHEN("the client sends REST with an offset, then RETR")
        {
            running.client.command("REST", std::to_string(ALREADY_SENT));
            std::string received;
            running.client.retrieve("file.bin", received);

            THEN("only the bytes from the offset are sent")
            {
                CHECK(received == FILE_CONTENTS.substr(ALREADY_SENT));
            }
        }

        WHEN("the client sends REST, completes one transfer, then starts another")
        {
            running.client.command("REST", std::to_string(ALREADY_SENT));
            std::string first;
            running.client.retrieve("file.bin", first);
            std::string second;
            running.client.retrieve("file.bin", second);

            THEN("the second transfer starts from the beginning")
            {
                CHECK(second == FILE_CONTENTS);
            }
        }
    }
}

SCENARIO("Checksums, sizes and deleting", "[server][session]")
{
    GIVEN("a session and a file in the root directory")
    {
        RunningSession running;
        writeFile(running.folder.path / "file.bin", "123456789");

        WHEN("the client sends XCRC for it")
        {
            const Core::Reply reply = running.client.command("XCRC", "file.bin");

            THEN("the session replies 250 with its CRC32 as 8 hex digits")
            {
                CHECK(reply.code == 250);
                CHECK(reply.lines.front() == "CBF43926");
            }
        }

        WHEN("the client sends SIZE for it")
        {
            const Core::Reply reply = running.client.command("SIZE", "file.bin");

            THEN("the session replies 213 with its size")
            {
                CHECK(reply.code == 213);
                CHECK(reply.lines.front() == "9");
            }
        }

        WHEN("the client sends DELE for it")
        {
            const Core::Reply reply = running.client.command("DELE", "file.bin");

            THEN("the session replies 250 and the file is gone")
            {
                CHECK(reply.code == 250);
                CHECK_FALSE(std::filesystem::exists(running.folder.path / "file.bin"));
            }
        }
    }
}

SCENARIO("Handling commands that cannot be carried out", "[server][session]")
{
    GIVEN("a session with a connected client")
    {
        RunningSession running;

        WHEN("the client sends a line that is not a valid command")
        {
            const Core::Reply reply = running.client.rawLine("R3TR file.bin");

            THEN("the session replies 500 and carries on")
            {
                CHECK(reply.code == 500);
                CHECK(running.client.command("QUIT").code == 221);
            }
        }

        WHEN("the client sends a command the server does not support")
        {
            const Core::Reply reply = running.client.command("NOOP");

            THEN("the session replies 502 and carries on")
            {
                CHECK(reply.code == 502);
                CHECK(running.client.command("QUIT").code == 221);
            }
        }

        WHEN("the client sends STOR without PASV first")
        {
            const Core::Reply reply = running.client.command("STOR", "file.bin");

            THEN("the session replies 425")
            {
                CHECK(reply.code == 425);
            }
        }

        WHEN("the client asks for a file that does not exist")
        {
            const Core::Reply reply = running.client.command("RETR", "missing.bin");

            THEN("the session replies 550")
            {
                CHECK(reply.code == 550);
            }
        }

        WHEN("the client sends REST with something that is not a whole number")
        {
            const Core::Reply reply = running.client.command("REST", "abc");

            THEN("the session replies 501")
            {
                CHECK(reply.code == 501);
            }
        }
    }

    GIVEN("a session with a short reply timeout")
    {
        Core::Timeouts shortTimeouts;
        shortTimeouts.reply = std::chrono::milliseconds(200);
        RunningSession running(shortTimeouts);

        WHEN("the client sends nothing for longer than the reply timeout")
        {
            const Core::Result<SessionReport> outcome = running.finish();

            THEN("the session ends with TimedOut")
            {
                REQUIRE_FALSE(outcome.ok());
                CHECK(outcome.error().code == Core::ErrorCode::TimedOut);
            }
        }
    }
}