/***************************************************************************
*
* File: TestServer.cpp
* Author: Ewan Begg
* Description: Acceptance tests for the Server API: starting, stopping and
*              reporting completed sessions.
*
***************************************************************************/

#include <catch2/catch_test_macros.hpp>

#include "Server.hpp"

using namespace FTP::Server;

SCENARIO("Starting and stopping the server", "[server][api]")
{
    GIVEN("settings with an existing root directory and port 0")
    {
        WHEN("the server is started")
        {
            THEN("start returns straight away, the server is running and reports the port it chose")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("the server is started twice")
        {
            THEN("the second start fails with Busy")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("a running server is stopped")
        {
            THEN("it is no longer running and new clients cannot connect")
            {
                FAIL("Not implemented");
            }
        }
    }

    GIVEN("settings whose root directory does not exist")
    {
        WHEN("a server is created")
        {
            THEN("construction is rejected as invalid")
            {
                FAIL("Not implemented");
            }
        }
    }

    GIVEN("a port that is already in use")
    {
        WHEN("the server is started on it")
        {
            THEN("start fails with SocketError")
            {
                FAIL("Not implemented");
            }
        }
    }
}

SCENARIO("Reporting a completed session", "[server][api]")
{
    GIVEN("a running server and a connected client")
    {
        WHEN("the client deploys two files and quits")
        {
            THEN("the callback is called once, listing both files and the client's address")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("the client deploys a file, deletes it, and quits")
        {
            THEN("the callback is called with no deployed files")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("the client disconnects without quitting")
        {
            THEN("the callback is not called and the server accepts the next client")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("the server is stopped during the session")
        {
            THEN("the callback is not called")
            {
                FAIL("Not implemented");
            }
        }
    }
}
