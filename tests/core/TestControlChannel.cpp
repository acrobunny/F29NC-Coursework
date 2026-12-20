/***************************************************************************
*
* File: TestControlChannel.cpp
* Author: Ewan Begg
* Description: Acceptance tests for the Core Control Channel part:
*              commands, replies and the control connection.
*
***************************************************************************/

#include <catch2/catch_test_macros.hpp>

#include "Command.hpp"
#include "ControlChannel.hpp"
#include "Reply.hpp"

using namespace FTP::Core;

SCENARIO("Formatting and parsing commands", "[core][control_channel]")
{
    GIVEN("a command with an argument")
    {
        WHEN("it is formatted and parsed back")
        {
            THEN("the result matches the original command")
            {
                FAIL("Not implemented");
            }
        }
    }

    GIVEN("a line with a lower-case action and an argument containing spaces")
    {
        WHEN("it is parsed")
        {
            THEN("the action is upper case and the argument is kept whole")
            {
                FAIL("Not implemented");
            }
        }
    }

    GIVEN("a line that is not a valid command")
    {
        WHEN("it is parsed")
        {
            THEN("no command is returned")
            {
                FAIL("Not implemented");
            }
        }
    }
}

SCENARIO("Formatting and parsing replies", "[core][control_channel]")
{
    GIVEN("a single-line reply")
    {
        WHEN("it is formatted and fed to a reply parser")
        {
            THEN("the parser returns the same reply straight away")
            {
                FAIL("Not implemented");
            }
        }
    }

    GIVEN("a multi-line reply")
    {
        WHEN("its lines are fed to a reply parser one at a time")
        {
            THEN("the reply is returned only after its final line")
            {
                FAIL("Not implemented");
            }
        }
    }

    GIVEN("a malformed reply line")
    {
        WHEN("it is fed to a reply parser")
        {
            THEN("no reply is returned and the parser is ready for the next reply")
            {
                FAIL("Not implemented");
            }
        }
    }
}

SCENARIO("Exchanging commands and replies over a connection", "[core][control_channel]")
{
    GIVEN("a client and a server control channel connected to each other")
    {
        WHEN("the client sends a command")
        {
            THEN("the server reads the same command")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("the server sends a multi-line reply")
        {
            THEN("the client reads it as one reply")
            {
                FAIL("Not implemented");
            }
        }
    }

    GIVEN("a socket that is not connected")
    {
        WHEN("a control channel is created from it")
        {
            THEN("construction is rejected as invalid")
            {
                FAIL("Not implemented");
            }
        }
    }
}

SCENARIO("Reading from a connection that misbehaves", "[core][control_channel]")
{
    GIVEN("a connected control channel")
    {
        WHEN("a line arrives split across several packets")
        {
            THEN("it is read as one line")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("the peer sends nothing for longer than the reply timeout")
        {
            THEN("the read fails with TimedOut")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("the peer closes the connection part-way through a line")
        {
            THEN("the read fails with ConnectionClosed")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("the peer sends more than the maximum line length without CRLF")
        {
            THEN("the read fails with LineTooLong")
            {
                FAIL("Not implemented");
            }
        }
    }
}
