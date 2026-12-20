/***************************************************************************
*
* File: TestRootDirectory.cpp
* Author: Ewan Begg
* Description: Acceptance tests for RootDirectory: keeping every file
*              inside the server's root directory.
*
***************************************************************************/

#include <catch2/catch_test_macros.hpp>

#include <stdexcept>

#include "CoreTestSupport.hpp"
#include "RootDirectory.hpp"

using namespace FTP::Server;
using CoreTestSupport::TemporaryFolder;

SCENARIO("Keeping files inside the root directory", "[server][file_access]")
{
    GIVEN("a root directory")
    {
        TemporaryFolder folder;
        const RootDirectory root(folder.path);

        WHEN("a plain file name is resolved")
        {
            const auto resolved = root.resolve("file.bin");

            THEN("the path is that name inside the root directory")
            {
                REQUIRE(resolved.has_value());
                CHECK(*resolved == folder.path / "file.bin");
            }
        }

        WHEN("a name containing \"..\" is resolved")
        {
            THEN("it is refused")
            {
                CHECK_FALSE(root.resolve("../file.bin").has_value());
            }
        }

        WHEN("an absolute path is resolved")
        {
            THEN("it is refused")
            {
                CHECK_FALSE(root.resolve("/tmp/file.bin").has_value());
            }
        }

        WHEN("a name containing a directory is resolved")
        {
            THEN("it is refused")
            {
                CHECK_FALSE(root.resolve("folder/file.bin").has_value());
                CHECK_FALSE(root.resolve("folder\\file.bin").has_value());
            }
        }

        WHEN("an empty name, \".\" or \"..\" is resolved")
        {
            THEN("it is refused")
            {
                CHECK_FALSE(root.resolve("").has_value());
                CHECK_FALSE(root.resolve(".").has_value());
                CHECK_FALSE(root.resolve("..").has_value());
            }
        }
    }

    GIVEN("a path that is not an existing directory")
    {
        TemporaryFolder folder;

        WHEN("a root directory is created from it")
        {
            THEN("construction is rejected as invalid")
            {
                CHECK_THROWS_AS(RootDirectory(folder.path / "missing"), std::invalid_argument);
            }
        }
    }
}