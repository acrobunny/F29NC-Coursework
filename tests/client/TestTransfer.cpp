/***************************************************************************
*
* File: TestTransfer.cpp
* Author: Ewan Begg
* Description: Acceptance tests for Transfer: each request's exchange with
*              the server, and how its result is decided.
*
***************************************************************************/

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <string>
#include <vector>

#include "ClientTestSupport.hpp"
#include "CoreTestSupport.hpp"
#include "Transfer.hpp"

using namespace FTP;
using namespace FTP::Client;
using namespace ClientTestSupport;
using namespace CoreTestSupport;

namespace
{
    const std::string FILE_CONTENTS = makeContents(400000);

    /* Where an earlier attempt is taken to have stopped; more than one chunk in */
    constexpr std::size_t ALREADY_IN_PLACE = 150000;

    using Direction = TransferRequest::Direction;

    /* Run one request to the end on this thread, recording its progress */
    TransferResult runTransfer(const ClientSettings& settings, TransferRequest request,
                               RequestRecorder* recorder = nullptr)
    {
        boost::asio::io_context ioContext;
        Transfer transfer(ioContext, settings, std::move(request));
        return transfer.run(recorder != nullptr ? recorder->onProgress() : TransferProgress{});
    }

    /* True if no progress value is before @p offset, i.e. nothing before it was sent again */
    bool startsFrom(const std::vector<std::uint64_t>& progress, std::uint64_t offset)
    {
        bool fromOffset = !progress.empty();
        for (const std::uint64_t bytesSoFar : progress)
        {
            fromOffset = fromOffset && bytesSoFar > offset;
        }
        return fromOffset;
    }
} // namespace

SCENARIO("Deploying and retrieving files", "[client][transfer]")
{
    GIVEN("a running server")
    {
        RunningServer running;
        TemporaryFolder localFolder;

        WHEN("a file is deployed")
        {
            writeFile(localFolder.path / "file.bin", FILE_CONTENTS);
            const TransferResult result = runTransfer(running.clientSettings(),
                                                      {Direction::Deploy, localFolder.path / "file.bin", "file.bin"});

            THEN("the server's copy is identical and the result is Succeeded")
            {
                CHECK(result.outcome == Outcome::Succeeded);
                CHECK_FALSE(result.error.has_value());
                CHECK(result.bytesTransferred == FILE_CONTENTS.size());
                CHECK(readFile(running.rootFolder.path / "file.bin") == FILE_CONTENTS);
            }

            THEN("the server reports the session as complete with the file listed")
            {
                REQUIRE(running.collector.waitFor(1));
                CHECK(running.collector.reports()[0].deployedFiles == std::vector<std::string>{"file.bin"});
            }
        }

        WHEN("a file is retrieved")
        {
            writeFile(running.rootFolder.path / "file.bin", FILE_CONTENTS);
            const TransferResult result = runTransfer(running.clientSettings(),
                                                      {Direction::Retrieve, localFolder.path / "file.bin", "file.bin"});

            THEN("the local copy is identical and the result is Succeeded")
            {
                CHECK(result.outcome == Outcome::Succeeded);
                CHECK(readFile(localFolder.path / "file.bin") == FILE_CONTENTS);
            }
        }

        WHEN("a file the server does not have is retrieved")
        {
            const TransferResult result = runTransfer(running.clientSettings(),
                                                      {Direction::Retrieve, localFolder.path / "missing.bin", "missing.bin"});

            THEN("the result is Failed with RemoteError")
            {
                CHECK(result.outcome == Outcome::Failed);
                REQUIRE(result.error.has_value());
                CHECK(result.error->code == Core::ErrorCode::RemoteError);
            }
        }
    }
}

SCENARIO("Resuming interrupted transfers", "[client][transfer][resume]")
{
    GIVEN("a deploy whose connection drops part-way")
    {
        TemporaryFolder localFolder;
        const std::string bigFile = makeContents(4 * 1024 * 1024);
        writeFile(localFolder.path / "file.bin", bigFile);

        WHEN("the deploy ends")
        {
            DroppingServer dropping;
            const TransferResult result = runTransfer(dropping.clientSettings(),
                                                      {Direction::Deploy, localFolder.path / "file.bin", "file.bin"});

            THEN("the result is Interrupted")
            {
                CHECK(result.outcome == Outcome::Interrupted);
                REQUIRE(result.error.has_value());
                CHECK(Core::isResumable(result.error->code));
            }
        }

        WHEN("it is then resumed")
        {
            /* The server is left holding the first part, as after the drop */
            RunningServer running;
            writeFile(running.rootFolder.path / "file.bin", bigFile.substr(0, ALREADY_IN_PLACE));

            RequestRecorder recorder;
            const TransferResult result = runTransfer(running.clientSettings(),
                                                      {Direction::Deploy, localFolder.path / "file.bin", "file.bin", true},
                                                      &recorder);

            THEN("only the missing part is sent and the server's copy is identical")
            {
                CHECK(result.outcome == Outcome::Succeeded);
                CHECK(startsFrom(recorder.allProgress(), ALREADY_IN_PLACE));
                CHECK(readFile(running.rootFolder.path / "file.bin") == bigFile);
            }
        }
    }

    GIVEN("a retrieve whose connection drops part-way")
    {
        /* The local folder is left holding the first part, as after the drop */
        RunningServer running;
        TemporaryFolder localFolder;
        writeFile(running.rootFolder.path / "file.bin", FILE_CONTENTS);
        writeFile(localFolder.path / "file.bin", FILE_CONTENTS.substr(0, ALREADY_IN_PLACE));

        WHEN("it is then resumed")
        {
            RequestRecorder recorder;
            const TransferResult result = runTransfer(running.clientSettings(),
                                                      {Direction::Retrieve, localFolder.path / "file.bin", "file.bin", true},
                                                      &recorder);

            THEN("only the missing part is fetched and the local copy is identical")
            {
                CHECK(result.outcome == Outcome::Succeeded);
                CHECK(startsFrom(recorder.allProgress(), ALREADY_IN_PLACE));
                CHECK(readFile(localFolder.path / "file.bin") == FILE_CONTENTS);
            }
        }
    }

    GIVEN("a server that stops responding")
    {
        SilentServer silent;
        ClientSettings settings = silent.clientSettings();
        settings.timeouts.reply = std::chrono::milliseconds(300);
        TemporaryFolder localFolder;
        writeFile(localFolder.path / "file.bin", FILE_CONTENTS);

        WHEN("a request is made")
        {
            const TransferResult result = runTransfer(settings, {Direction::Deploy, localFolder.path / "file.bin", "file.bin"});

            THEN("the result is Interrupted with TimedOut")
            {
                CHECK(result.outcome == Outcome::Interrupted);
                REQUIRE(result.error.has_value());
                CHECK(result.error->code == Core::ErrorCode::TimedOut);
            }
        }
    }
}

SCENARIO("Verifying transfers", "[client][transfer][checksum]")
{
    GIVEN("a resumed deploy onto a corrupted partial copy")
    {
        RunningServer running;
        TemporaryFolder localFolder;
        writeFile(localFolder.path / "file.bin", FILE_CONTENTS);
        writeFile(running.rootFolder.path / "file.bin", std::string(ALREADY_IN_PLACE, 'X'));

        WHEN("the deploy finishes")
        {
            const TransferResult result = runTransfer(running.clientSettings(),
                                                      {Direction::Deploy, localFolder.path / "file.bin", "file.bin", true});

            THEN("the result is Failed with ChecksumMismatch")
            {
                CHECK(result.outcome == Outcome::Failed);
                REQUIRE(result.error.has_value());
                CHECK(result.error->code == Core::ErrorCode::ChecksumMismatch);
            }

            THEN("the server's copy has been deleted and the session reports no files")
            {
                CHECK_FALSE(std::filesystem::exists(running.rootFolder.path / "file.bin"));
                REQUIRE(running.collector.waitFor(1));
                CHECK(running.collector.reports()[0].deployedFiles.empty());
            }
        }
    }

    GIVEN("a resumed retrieve onto a corrupted partial copy")
    {
        RunningServer running;
        TemporaryFolder localFolder;
        writeFile(running.rootFolder.path / "file.bin", FILE_CONTENTS);
        writeFile(localFolder.path / "file.bin", std::string(ALREADY_IN_PLACE, 'X'));

        WHEN("the retrieve finishes")
        {
            const TransferResult result = runTransfer(running.clientSettings(),
                                                      {Direction::Retrieve, localFolder.path / "file.bin", "file.bin", true});

            THEN("the result is Failed with ChecksumMismatch and the local copy is deleted")
            {
                CHECK(result.outcome == Outcome::Failed);
                REQUIRE(result.error.has_value());
                CHECK(result.error->code == Core::ErrorCode::ChecksumMismatch);
                CHECK_FALSE(std::filesystem::exists(localFolder.path / "file.bin"));
            }
        }
    }
}