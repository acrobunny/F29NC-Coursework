/***************************************************************************
*
* File: TestClient.cpp
* Author: Ewan Begg
* Description: Acceptance tests for the Client API: non-blocking requests,
*              callbacks and busy handling.
*
***************************************************************************/

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <future>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>

#include "Client.hpp"
#include "ClientTestSupport.hpp"
#include "CoreTestSupport.hpp"

using namespace FTP;
using namespace FTP::Client;
using namespace ClientTestSupport;
using namespace CoreTestSupport;

namespace
{
    const std::string FILE_CONTENTS = makeContents(300000);

    /**
    * Holds a request part-way: its progress callback waits until the gate is
    * opened, so the transfer cannot finish before the test says so.
    */
    class Gate
    {
    private:
        std::mutex lock;
        std::condition_variable opened;
        bool isOpen = false;

    public:
        /** A progress callback that records into @p recorder, then waits for the gate. */
        TransferProgress heldProgress(RequestRecorder& recorder)
        {
            TransferProgress record = recorder.onProgress();
            return [this, record](std::uint64_t bytesSoFar, std::uint64_t totalBytes)
            {
                record(bytesSoFar, totalBytes);
                std::unique_lock<std::mutex> guard(lock);
                opened.wait(guard, [this]()
                {
                    return isOpen;
                });
            };
        }

        void open()
        {
            const std::lock_guard<std::mutex> guard(lock);
            isOpen = true;
            opened.notify_all();
        }
    };
} // namespace

SCENARIO("Making requests without blocking", "[client][api]")
{
    GIVEN("a client and a running server")
    {
        RunningServer running;
        TemporaryFolder localFolder;
        writeFile(localFolder.path / "file.bin", FILE_CONTENTS);

        RequestRecorder recorder;
        Gate gate;
        FTP::Client::Client client(running.clientSettings());

        WHEN("a deploy is requested")
        {
            const Core::Result<void> started = client.deploy(localFolder.path / "file.bin", "file.bin",
                                                             recorder.onComplete(), gate.heldProgress(recorder));
            const bool finishedBeforeReturn = !recorder.allResults().empty();

            gate.open();
            recorder.waitForResult();

            THEN("the call returns before the transfer finishes")
            {
                CHECK(started.ok());
                CHECK_FALSE(finishedBeforeReturn);
            }

            THEN("the completion callback is called once, with Succeeded")
            {
                REQUIRE(recorder.allResults().size() == 1);
                CHECK(recorder.allResults()[0].outcome == Outcome::Succeeded);
            }

            THEN("progress is reported, ending at the file's full size")
            {
                REQUIRE_FALSE(recorder.allProgress().empty());
                CHECK(recorder.allProgress().back() == FILE_CONTENTS.size());
            }
        }

        WHEN("a second request is made while the first is running")
        {
            client.deploy(localFolder.path / "file.bin", "file.bin", recorder.onComplete(), gate.heldProgress(recorder));
            const Core::Result<void> second = client.retrieve("file.bin", localFolder.path / "copy.bin",
                                                              recorder.onComplete());
            const bool busyDuringFirst = client.isBusy();

            gate.open();
            recorder.waitForResult();

            THEN("it is refused with Busy and the first carries on")
            {
                REQUIRE_FALSE(second.ok());
                CHECK(second.error().code == Core::ErrorCode::Busy);
                CHECK(busyDuringFirst);
                REQUIRE(recorder.allResults().size() == 1);
                CHECK(recorder.allResults()[0].outcome == Outcome::Succeeded);
            }
        }

        WHEN("the next request is made as soon as the first's callback has run")
        {
            client.deploy(localFolder.path / "file.bin", "file.bin", recorder.onComplete());
            recorder.waitForResult();

            RequestRecorder nextRecorder;
            const Core::Result<void> next = client.retrieve("file.bin", localFolder.path / "copy.bin",
                                                            nextRecorder.onComplete());
            nextRecorder.waitForResult();

            THEN("it is accepted and runs to completion")
            {
                CHECK(next.ok());
                REQUIRE(nextRecorder.allResults().size() == 1);
                CHECK(nextRecorder.allResults()[0].outcome == Outcome::Succeeded);
            }

            gate.open();
        }

        WHEN("the next request is started from inside the completion callback")
        {
            RequestRecorder nextRecorder;
            std::promise<Core::Result<void>> nextStarted;

            client.deploy(localFolder.path / "file.bin", "file.bin",
            [&client, &nextRecorder, &nextStarted, &localFolder](const TransferResult& /*result*/)
            {
                nextStarted.set_value(client.retrieve("file.bin", localFolder.path / "copy.bin",
                                                      nextRecorder.onComplete()));
            });

            const Core::Result<void> next = nextStarted.get_future().get();
            nextRecorder.waitForResult();

            THEN("it is accepted and runs to completion")
            {
                CHECK(next.ok());
                REQUIRE(nextRecorder.allResults().size() == 1);
                CHECK(readFile(localFolder.path / "copy.bin") == FILE_CONTENTS);
            }

            gate.open();
        }

        WHEN("the client is destroyed during a request")
        {
            /* A server that never answers keeps the request running */
            SilentServer silent;
            RequestRecorder silentRecorder;
            auto doomedClient = std::make_unique<FTP::Client::Client>(silent.clientSettings());
            doomedClient->deploy(localFolder.path / "file.bin", "file.bin", silentRecorder.onComplete());

            const auto started = std::chrono::steady_clock::now();
            doomedClient.reset();
            const auto waited = std::chrono::steady_clock::now() - started;

            THEN("the request stops and its callback is not called")
            {
                CHECK(waited < std::chrono::seconds(2));
                CHECK(silentRecorder.allResults().empty());
            }

            gate.open();
        }
    }

    GIVEN("settings with no host")
    {
        ClientSettings settings;
        settings.host = "";

        WHEN("a client is created")
        {
            THEN("construction is rejected as invalid")
            {
                CHECK_THROWS_AS(FTP::Client::Client(settings), std::invalid_argument);
            }
        }
    }
}