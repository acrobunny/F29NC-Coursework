/***************************************************************************
*
* File: TestErrorsAndSettings.cpp
* Author: Ewan Begg
* Description: Acceptance tests for the Core Errors and Settings part.
*
***************************************************************************/

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <variant>

#include "Result.hpp"

using namespace FTP::Core;

SCENARIO("Classifying failures", "[core][errors]")
{
    GIVEN("an error caused by the connection dropping or timing out")
    {
        WHEN("it is checked")
        {
            THEN("it is resumable")
            {
                CHECK(isResumable(ErrorCode::ConnectionClosed));
                CHECK(isResumable(ErrorCode::TimedOut));
                CHECK(isResumable(ErrorCode::SocketError));
            }
        }
    }

    GIVEN("an error that retrying cannot fix, such as a checksum mismatch")
    {
        WHEN("it is checked")
        {
            THEN("it is not resumable")
            {
                CHECK_FALSE(isResumable(ErrorCode::ChecksumMismatch));
                CHECK_FALSE(isResumable(ErrorCode::FileError));
                CHECK_FALSE(isResumable(ErrorCode::RemoteError));
                CHECK_FALSE(isResumable(ErrorCode::Malformed));
                CHECK_FALSE(isResumable(ErrorCode::LineTooLong));
                CHECK_FALSE(isResumable(ErrorCode::Busy));
            }
        }
    }
}

SCENARIO("Returning results", "[core][errors]")
{
    GIVEN("a successful result")
    {
        const Result<std::string> result = std::string("value");

        WHEN("its value is read")
        {
            THEN("the value is returned")
            {
                REQUIRE(result.ok());
                CHECK(result.value() == "value");
            }
        }
    }

    GIVEN("a failed result")
    {
        const Result<std::string> result = Error{ErrorCode::FileError, "cannot open"};

        WHEN("its value is read without checking it first")
        {
            THEN("an exception is thrown, as this is a programming error")
            {
                CHECK_FALSE(result.ok());
                CHECK_THROWS_AS(result.value(), std::bad_variant_access);
            }
        }
    }
}