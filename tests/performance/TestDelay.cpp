/***************************************************************************
*
* File: TestDelay.cpp
* Author: Ewan Begg
* Description: Measures end-to-end delay: how long a request for a tiny
*              file takes, from the call to the completion callback.
*              Writes <output>/delay.csv.
*
***************************************************************************/

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "PerformanceSupport.hpp"

using namespace RemoteTests;

SCENARIO("End-to-end delay", "[performance][delay]")
{
    GIVEN("the remote server and a 1 KiB file")
    {
        ScratchFolder folder;
        WaitingClient client;
        const std::string contents = makeContents(1024);
        writeFile(folder.path / "delay.bin", contents);

        WHEN("it is uploaded, downloaded and sent over raw TCP, --runs times each")
        {
            CsvFile csv("delay.csv", "run,method,seconds");
            std::vector<double> uploads;
            std::vector<double> downloads;
            std::vector<double> rawSends;
            std::size_t failures = 0;

            for (std::size_t run = 1; run <= remoteOptions().runs; ++run)
            {
                const TimedResult uploaded = client.deploy(folder.path / "delay.bin", "delay.bin");
                const TimedResult downloaded = client.retrieve("delay.bin", folder.path / "delay-copy.bin");
                const std::optional<double> raw = sendRaw(contents);

                failures += uploaded.result.outcome == Outcome::Succeeded ? 0 : 1;
                failures += downloaded.result.outcome == Outcome::Succeeded ? 0 : 1;
                failures += raw.has_value() ? 0 : 1;

                uploads.push_back(uploaded.seconds);
                downloads.push_back(downloaded.seconds);
                csv.row(run, "upload", uploaded.seconds);
                csv.row(run, "download", downloaded.seconds);
                if (raw.has_value())
                {
                    rawSends.push_back(*raw);
                    csv.row(run, "raw", *raw);
                }
            }

            std::cout << "\nEnd-to-end delay, 1 KiB file, " << remoteOptions().runs << " runs\n";
            printSummary("  upload (library)", Summary(uploads), "ms", 1000.0);
            printSummary("  download (library)", Summary(downloads), "ms", 1000.0);
            printSummary("  raw TCP send", Summary(rawSends), "ms", 1000.0);

            THEN("every transfer succeeds")
            {
                CHECK(failures == 0);
            }
        }
    }
}