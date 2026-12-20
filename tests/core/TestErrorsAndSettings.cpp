/***************************************************************************
*
* File: TestErrorsAndSettings.cpp
* Author: Ewan Begg
* Description: Acceptance tests for the Core Errors and Settings part.
*
***************************************************************************/

#include <catch2/catch_test_macros.hpp>

#include "Result.hpp"
#include "Timeouts.hpp"

using namespace FTP::Core;

SCENARIO("Classifying failures", "[core][errors]")
{
    GIVEN("an error caused by the connection dropping or timing out")
    {
        WHEN("it is checked")
        {
            THEN("it is resumable")
            {
                FAIL("Not implemented");
            }
        }
    }

    GIVEN("an error that retrying cannot fix, such as a checksum mismatch")
    {
        WHEN("it is checked")
        {
            THEN("it is not resumable")
            {
                FAIL("Not implemented");
            }
        }
    }
}

SCENARIO("Returning results", "[core][errors]")
{
    GIVEN("a successful result")
    {
        WHEN("its value is read")
        {
            THEN("the value is returned")
            {
                FAIL("Not implemented");
            }
        }
    }

    GIVEN("a failed result")
    {
        WHEN("its value is read without checking it first")
        {
            THEN("an exception is thrown, as this is a programming error")
            {
                FAIL("Not implemented");
            }
        }
    }
}
