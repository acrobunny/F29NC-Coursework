/***************************************************************************
*
* File: TestSession.cpp
* Author: Ewan Begg
* Description: Acceptance tests for Session: how the server answers each
*              command.
*
***************************************************************************/

#include <catch2/catch_test_macros.hpp>

#include "Session.hpp"

using namespace FTP::Server;

SCENARIO("Storing and serving files", "[server][session]")
{
    GIVEN("a session with a connected client")
    {
        WHEN("the client connects")
        {
            THEN("the session greets it with 220")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("the client sends PASV, then STOR with a file")
        {
            THEN("the session replies 227, 150 then 226, and the stored file is identical")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("the client sends PASV, then RETR for a file in the root directory")
        {
            THEN("the session replies 227, 150 then 226, and the client receives an identical file")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("the client sends QUIT")
        {
            THEN("the session replies 221 and returns a report")
            {
                FAIL("Not implemented");
            }
        }
    }
}

SCENARIO("Resuming transfers", "[server][session][resume]")
{
    GIVEN("a session and the first part of a file already in the root directory")
    {
        WHEN("the client sends REST with that size, then STOR with the rest")
        {
            THEN("the session replies 350 and the stored file is complete")
            {
                FAIL("Not implemented");
            }
        }
    }

    GIVEN("a session and a whole file in the root directory")
    {
        WHEN("the client sends REST with an offset, then RETR")
        {
            THEN("only the bytes from the offset are sent")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("the client sends REST, completes one transfer, then starts another")
        {
            THEN("the second transfer starts from the beginning")
            {
                FAIL("Not implemented");
            }
        }
    }
}

SCENARIO("Checksums, sizes and deleting", "[server][session]")
{
    GIVEN("a session and a file in the root directory")
    {
        WHEN("the client sends XCRC for it")
        {
            THEN("the session replies 250 with its CRC32 as 8 hex digits")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("the client sends SIZE for it")
        {
            THEN("the session replies 213 with its size")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("the client sends DELE for it")
        {
            THEN("the session replies 250 and the file is gone")
            {
                FAIL("Not implemented");
            }
        }
    }
}

SCENARIO("Handling commands that cannot be carried out", "[server][session]")
{
    GIVEN("a session with a connected client")
    {
        WHEN("the client sends a line that is not a valid command")
        {
            THEN("the session replies 500 and carries on")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("the client sends a command the server does not support")
        {
            THEN("the session replies 502 and carries on")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("the client sends STOR without PASV first")
        {
            THEN("the session replies 425")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("the client asks for a file that does not exist")
        {
            THEN("the session replies 550")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("the client sends REST with something that is not a whole number")
        {
            THEN("the session replies 501")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("the client sends nothing for longer than the reply timeout")
        {
            THEN("the session ends with TimedOut")
            {
                FAIL("Not implemented");
            }
        }
    }
}
