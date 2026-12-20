/***************************************************************************
*
* File: TestControlChannel.cpp
* Author: Ewan Begg
* Description: Acceptance tests for the Core Control Channel part:
*              commands, replies and the control connection.
*
***************************************************************************/

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <stdexcept>
#include <string>
#include <vector>

#include <boost/asio/buffer.hpp>
#include <boost/asio/write.hpp>

#include "Command.hpp"
#include "ControlChannel.hpp"
#include "CoreTestSupport.hpp"
#include "Reply.hpp"

using namespace FTP::Core;
using namespace CoreTestSupport;

namespace
{
    /* Short limits so timeout tests finish quickly */
    Timeouts shortTimeouts()
    {
        Timeouts timeouts;
        timeouts.reply = std::chrono::milliseconds(200);
        return timeouts;
    }

    /* A ControlChannel on one end of a pair; the test writes raw bytes to the other end */
    struct ChannelAndPeer
    {
        SocketPair sockets;
        ControlChannel channel{std::move(sockets.first), shortTimeouts()};

        void peerSends(const std::string& bytes)
        {
            boost::asio::write(sockets.second, boost::asio::buffer(bytes));
        }
    };
} // namespace

SCENARIO("Formatting and parsing commands", "[core][control_channel]")
{
    GIVEN("a command with an argument")
    {
        const Command original{"STOR", "file.bin"};

        WHEN("it is formatted and parsed back")
        {
            const std::optional<Command> parsed = parseCommand(formatCommand(original));

            THEN("the result matches the original command")
            {
                REQUIRE(parsed.has_value());
                CHECK(parsed->action == "STOR");
                CHECK(parsed->argument == "file.bin");
            }
        }
    }

    GIVEN("a line with a lower-case action and an argument containing spaces")
    {
        const std::string line = "stor my file.bin";

        WHEN("it is parsed")
        {
            const std::optional<Command> parsed = parseCommand(line);

            THEN("the action is upper case and the argument is kept whole")
            {
                REQUIRE(parsed.has_value());
                CHECK(parsed->action == "STOR");
                CHECK(parsed->argument == "my file.bin");
            }
        }
    }

    GIVEN("a line that is not a valid command")
    {
        WHEN("it is parsed")
        {
            THEN("no command is returned")
            {
                CHECK_FALSE(parseCommand("").has_value());
                CHECK_FALSE(parseCommand("RETRIEVE file.bin").has_value());
                CHECK_FALSE(parseCommand("R3TR file.bin").has_value());
            }
        }
    }
}

SCENARIO("Formatting and parsing replies", "[core][control_channel]")
{
    GIVEN("a single-line reply")
    {
        const Reply reply{ReplyCode::Ready, {"Ready"}};

        WHEN("it is formatted and fed to a reply parser")
        {
            ReplyParser parser;
            const std::optional<Reply> parsed = parser.feed(formatReply(reply));

            THEN("the parser returns the same reply straight away")
            {
                REQUIRE(parsed.has_value());
                CHECK(parsed->code == ReplyCode::Ready);
                CHECK(parsed->lines == std::vector<std::string>{"Ready"});
            }
        }
    }

    GIVEN("a multi-line reply")
    {
        ReplyParser parser;

        WHEN("its lines are fed to a reply parser one at a time")
        {
            const std::optional<Reply> afterFirst = parser.feed("211-Features:");
            const std::optional<Reply> afterMiddle = parser.feed(" SIZE");
            const std::optional<Reply> afterLast = parser.feed("211 End");

            THEN("the reply is returned only after its final line")
            {
                CHECK_FALSE(afterFirst.has_value());
                CHECK_FALSE(afterMiddle.has_value());
                REQUIRE(afterLast.has_value());
                CHECK(afterLast->lines == std::vector<std::string>{"Features:", " SIZE", "End"});
            }
        }
    }

    GIVEN("a malformed reply line")
    {
        ReplyParser parser;

        WHEN("it is fed to a reply parser")
        {
            const std::optional<Reply> malformed = parser.feed("220_Ready");

            THEN("no reply is returned and the parser is ready for the next reply")
            {
                CHECK_FALSE(malformed.has_value());
                const std::optional<Reply> next = parser.feed("220 Ready");
                REQUIRE(next.has_value());
                CHECK(next->code == ReplyCode::Ready);
            }
        }
    }
}

SCENARIO("Exchanging commands and replies over a connection", "[core][control_channel]")
{
    GIVEN("a client and a server control channel connected to each other")
    {
        SocketPair sockets;
        ControlChannel server(std::move(sockets.first), Timeouts{});
        ControlChannel client(std::move(sockets.second), Timeouts{});

        WHEN("the client sends a command")
        {
            REQUIRE(client.sendCommand(Command{"RETR", "file.bin"}).ok());
            const Result<Command> received = server.readCommand();

            THEN("the server reads the same command")
            {
                REQUIRE(received.ok());
                CHECK(received.value().action == "RETR");
                CHECK(received.value().argument == "file.bin");
            }
        }

        WHEN("the server sends a multi-line reply")
        {
            REQUIRE(server.sendReply(Reply{211, {"Features:", " SIZE", "End"}}).ok());
            const Result<Reply> received = client.readReply();

            THEN("the client reads it as one reply")
            {
                REQUIRE(received.ok());
                CHECK(received.value().code == 211);
                CHECK(received.value().lines == std::vector<std::string>{"Features:", " SIZE", "End"});
            }
        }
    }

    GIVEN("a socket that is not connected")
    {
        boost::asio::io_context ioContext;

        WHEN("a control channel is created from it")
        {
            THEN("construction is rejected as invalid")
            {
                CHECK_THROWS_AS(ControlChannel(tcp::socket(ioContext), Timeouts{}), std::invalid_argument);
            }
        }
    }
}

SCENARIO("Reading from a connection that misbehaves", "[core][control_channel]")
{
    GIVEN("a connected control channel")
    {
        ChannelAndPeer connection;

        WHEN("a line arrives split across several packets")
        {
            connection.peerSends("220 Re");
            connection.peerSends("ady\r");
            connection.peerSends("\n");
            const Result<Reply> reply = connection.channel.readReply();

            THEN("it is read as one line")
            {
                REQUIRE(reply.ok());
                CHECK(reply.value().lines == std::vector<std::string>{"Ready"});
            }
        }

        WHEN("the peer sends nothing for longer than the reply timeout")
        {
            const auto started = std::chrono::steady_clock::now();
            const Result<Reply> reply = connection.channel.readReply();
            const auto waited = std::chrono::steady_clock::now() - started;

            THEN("the read fails with TimedOut")
            {
                REQUIRE_FALSE(reply.ok());
                CHECK(reply.error().code == ErrorCode::TimedOut);
                CHECK(waited < std::chrono::seconds(2));
            }
        }

        WHEN("the peer closes the connection part-way through a line")
        {
            connection.peerSends("220 Rea");
            connection.sockets.second.close();
            const Result<Reply> reply = connection.channel.readReply();

            THEN("the read fails with ConnectionClosed")
            {
                REQUIRE_FALSE(reply.ok());
                CHECK(reply.error().code == ErrorCode::ConnectionClosed);
            }
        }

        WHEN("the peer sends more than the maximum line length without CRLF")
        {
            connection.peerSends(std::string(9000, 'A'));
            const Result<Command> command = connection.channel.readCommand();

            THEN("the read fails with LineTooLong")
            {
                REQUIRE_FALSE(command.ok());
                CHECK(command.error().code == ErrorCode::LineTooLong);
            }
        }
    }
}