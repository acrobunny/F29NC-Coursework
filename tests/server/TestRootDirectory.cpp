/***************************************************************************
*
* File: TestRootDirectory.cpp
* Author: Ewan Begg
* Description: Acceptance tests for RootDirectory: keeping every file
*              inside the server's root directory.
*
***************************************************************************/

#include <catch2/catch_test_macros.hpp>

#include "RootDirectory.hpp"

using namespace FTP::Server;

SCENARIO("Keeping files inside the root directory", "[server][file_access]")
{
    GIVEN("a root directory")
    {
        WHEN("a plain file name is resolved")
        {
            THEN("the path is that name inside the root directory")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("a name containing \"..\" is resolved")
        {
            THEN("it is refused")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("an absolute path is resolved")
        {
            THEN("it is refused")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("a name containing a directory is resolved")
        {
            THEN("it is refused")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("an empty name, \".\" or \"..\" is resolved")
        {
            THEN("it is refused")
            {
                FAIL("Not implemented");
            }
        }
    }

    GIVEN("a path that is not an existing directory")
    {
        WHEN("a root directory is created from it")
        {
            THEN("construction is rejected as invalid")
            {
                FAIL("Not implemented");
            }
        }
    }
}
