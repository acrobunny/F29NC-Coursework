/***************************************************************************
*
* File: TestTransfer.cpp
* Author: Ewan Begg
* Description: Acceptance tests for Transfer: each request's exchange with
*              the server, and how its result is decided.
*
***************************************************************************/

#include <catch2/catch_test_macros.hpp>

#include "Transfer.hpp"

using namespace FTP::Client;

SCENARIO("Deploying and retrieving files", "[client][transfer]")
{
    GIVEN("a running server")
    {
        WHEN("a file is deployed")
        {
            THEN("the server's copy is identical and the result is Succeeded")
            {
                FAIL("Not implemented");
            }

            THEN("the server reports the session as complete with the file listed")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("a file is retrieved")
        {
            THEN("the local copy is identical and the result is Succeeded")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("a file the server does not have is retrieved")
        {
            THEN("the result is Failed with RemoteError")
            {
                FAIL("Not implemented");
            }
        }
    }
}

SCENARIO("Resuming interrupted transfers", "[client][transfer][resume]")
{
    GIVEN("a deploy whose connection drops part-way")
    {
        WHEN("the deploy ends")
        {
            THEN("the result is Interrupted")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("it is then resumed")
        {
            THEN("only the missing part is sent and the server's copy is identical")
            {
                FAIL("Not implemented");
            }
        }
    }

    GIVEN("a retrieve whose connection drops part-way")
    {
        WHEN("it is then resumed")
        {
            THEN("only the missing part is fetched and the local copy is identical")
            {
                FAIL("Not implemented");
            }
        }
    }

    GIVEN("a server that stops responding")
    {
        WHEN("a request is made")
        {
            THEN("the result is Interrupted with TimedOut")
            {
                FAIL("Not implemented");
            }
        }
    }
}

SCENARIO("Verifying transfers", "[client][transfer][checksum]")
{
    GIVEN("a resumed deploy onto a corrupted partial copy")
    {
        WHEN("the deploy finishes")
        {
            THEN("the result is Failed with ChecksumMismatch")
            {
                FAIL("Not implemented");
            }

            THEN("the server's copy has been deleted and the session reports no files")
            {
                FAIL("Not implemented");
            }
        }
    }

    GIVEN("a resumed retrieve onto a corrupted partial copy")
    {
        WHEN("the retrieve finishes")
        {
            THEN("the result is Failed with ChecksumMismatch and the local copy is deleted")
            {
                FAIL("Not implemented");
            }
        }
    }
}
