/***************************************************************************
*
* File: TestClient.cpp
* Author: Ewan Begg
* Description: Acceptance tests for the Client API: non-blocking requests,
*              callbacks and busy handling.
*
***************************************************************************/

#include <catch2/catch_test_macros.hpp>

#include "Client.hpp"

using namespace FTP::Client;

SCENARIO("Making requests without blocking", "[client][api]")
{
    GIVEN("a client and a running server")
    {
        WHEN("a deploy is requested")
        {
            THEN("the call returns before the transfer finishes")
            {
                FAIL("Not implemented");
            }

            THEN("the completion callback is called once, with Succeeded")
            {
                FAIL("Not implemented");
            }

            THEN("progress is reported, ending at the file's full size")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("a second request is made while the first is running")
        {
            THEN("it is refused with Busy and the first carries on")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("the client is destroyed during a request")
        {
            THEN("the request stops and its callback is not called")
            {
                FAIL("Not implemented");
            }
        }
    }

    GIVEN("settings with no host")
    {
        WHEN("a client is created")
        {
            THEN("construction is rejected as invalid")
            {
                FAIL("Not implemented");
            }
        }
    }
}
