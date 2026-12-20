/***************************************************************************
*
* File: TestRemoteTransfers.cpp
* Author: Ewan Begg
* Description: Integration tests: the client on this machine against the
*              server app on a remote machine (e.g. a Raspberry Pi), over
*              a real network link.
*
* Start the server app on the remote machine first, then run e.g.
*     ftp_integration_tests --host 192.168.0.10
*
***************************************************************************/

#include <catch2/catch_test_macros.hpp>

#include <string>

#include "RemoteSupport.hpp"

using namespace RemoteTests;

namespace
{
    constexpr std::size_t SMALL_FILE = std::size_t{1024} * 1024;
    constexpr std::size_t LARGE_FILE = std::size_t{32} * 1024 * 1024;

    /* Where an earlier attempt is taken to have stopped */
    constexpr std::size_t FIRST_PART = std::size_t{400} * 1024;

    /* True if no progress value is at or before @p offset, i.e. nothing before it was sent again */
    bool startsAfter(const std::vector<std::uint64_t>& progress, std::uint64_t offset)
    {
        bool after = !progress.empty();
        for (const std::uint64_t bytesSoFar : progress)
        {
            after = after && bytesSoFar > offset;
        }
        return after;
    }
} // namespace

SCENARIO("Round trips to the remote server", "[integration]")
{
    GIVEN("the remote server and a local file")
    {
        ScratchFolder folder;
        WaitingClient client;

        WHEN("a small file is uploaded, then downloaded")
        {
            const std::string contents = makeContents(SMALL_FILE);
            writeFile(folder.path / "small.bin", contents);
            const TimedResult uploaded = client.deploy(folder.path / "small.bin", "integration-small.bin");
            const TimedResult downloaded = client.retrieve("integration-small.bin", folder.path / "small-copy.bin");

            THEN("both succeed and the downloaded copy is identical")
            {
                CHECK(uploaded.result.outcome == Outcome::Succeeded);
                CHECK(downloaded.result.outcome == Outcome::Succeeded);
                CHECK(readFile(folder.path / "small-copy.bin") == contents);
            }
        }

        WHEN("a large file is uploaded, then downloaded")
        {
            const std::string contents = makeContents(LARGE_FILE);
            writeFile(folder.path / "large.bin", contents);
            const TimedResult uploaded = client.deploy(folder.path / "large.bin", "integration-large.bin");
            const TimedResult downloaded = client.retrieve("integration-large.bin", folder.path / "large-copy.bin");

            THEN("both succeed and the downloaded copy is identical")
            {
                CHECK(uploaded.result.outcome == Outcome::Succeeded);
                CHECK(downloaded.result.outcome == Outcome::Succeeded);
                CHECK(readFile(folder.path / "large-copy.bin") == contents);
            }
        }
    }
}

SCENARIO("Resuming over the network", "[integration][resume]")
{
    GIVEN("the remote server holding only the first part of a file")
    {
        ScratchFolder folder;
        WaitingClient client;
        const std::string contents = makeContents(SMALL_FILE);

        /* Upload just the first part under the full file's name, as if the link had dropped */
        writeFile(folder.path / "part.bin", contents.substr(0, FIRST_PART));
        REQUIRE(client.deploy(folder.path / "part.bin", "integration-resume.bin").result.outcome == Outcome::Succeeded);

        WHEN("the whole file's upload is resumed")
        {
            writeFile(folder.path / "whole.bin", contents);
            const TimedResult resumed = client.deploy(folder.path / "whole.bin", "integration-resume.bin", true);
            const TimedResult downloaded = client.retrieve("integration-resume.bin", folder.path / "copy.bin");

            THEN("only the missing part is sent and the server's copy is identical")
            {
                CHECK(resumed.result.outcome == Outcome::Succeeded);
                CHECK(startsAfter(resumed.progress, FIRST_PART));
                CHECK(readFile(folder.path / "copy.bin") == contents);
            }
        }
    }

    GIVEN("the remote server holding a whole file, and the first part of it locally")
    {
        ScratchFolder folder;
        WaitingClient client;
        const std::string contents = makeContents(SMALL_FILE);
        writeFile(folder.path / "whole.bin", contents);
        REQUIRE(client.deploy(folder.path / "whole.bin", "integration-resume.bin").result.outcome == Outcome::Succeeded);
        writeFile(folder.path / "copy.bin", contents.substr(0, FIRST_PART));

        WHEN("the download is resumed")
        {
            const TimedResult resumed = client.retrieve("integration-resume.bin", folder.path / "copy.bin", true);

            THEN("only the missing part is fetched and the local copy is identical")
            {
                CHECK(resumed.result.outcome == Outcome::Succeeded);
                CHECK(startsAfter(resumed.progress, FIRST_PART));
                CHECK(readFile(folder.path / "copy.bin") == contents);
            }
        }
    }
}

SCENARIO("Verifying over the network", "[integration][checksum]")
{
    GIVEN("the remote server holding a corrupted first part of a file")
    {
        ScratchFolder folder;
        WaitingClient client;
        writeFile(folder.path / "corrupt.bin", std::string(FIRST_PART, 'X'));
        REQUIRE(client.deploy(folder.path / "corrupt.bin", "integration-verify.bin").result.outcome == Outcome::Succeeded);

        WHEN("the real file's upload is resumed onto it")
        {
            writeFile(folder.path / "whole.bin", makeContents(SMALL_FILE));
            const TimedResult resumed = client.deploy(folder.path / "whole.bin", "integration-verify.bin", true);
            const TimedResult fetched = client.retrieve("integration-verify.bin", folder.path / "copy.bin");

            THEN("it fails with ChecksumMismatch and the server no longer has the file")
            {
                CHECK(resumed.result.outcome == Outcome::Failed);
                CHECK((resumed.result.error.has_value()
                       && resumed.result.error->code == FTP::Core::ErrorCode::ChecksumMismatch));
                CHECK(fetched.result.outcome == Outcome::Failed);
            }
        }
    }
}

SCENARIO("Requests that cannot succeed over the network", "[integration]")
{
    GIVEN("the remote server")
    {
        ScratchFolder folder;

        WHEN("a file the server does not have is downloaded")
        {
            WaitingClient client;
            const TimedResult fetched = client.retrieve("integration-missing.bin", folder.path / "missing.bin");

            THEN("the result is Failed with RemoteError")
            {
                CHECK(fetched.result.outcome == Outcome::Failed);
                CHECK((fetched.result.error.has_value()
                       && fetched.result.error->code == FTP::Core::ErrorCode::RemoteError));
            }
        }

        WHEN("a port with nothing listening is used")
        {
            FTP::Client::ClientSettings settings = remoteSettings();
            settings.port = 1;
            WaitingClient client(settings);
            writeFile(folder.path / "file.bin", "contents");
            const TimedResult uploaded = client.deploy(folder.path / "file.bin", "integration-refused.bin");

            THEN("the result is Interrupted, so it could be retried later")
            {
                CHECK(uploaded.result.outcome == Outcome::Interrupted);
            }
        }
    }
}