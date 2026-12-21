/***************************************************************************
*
* File: TestThroughput.cpp
* Author: Ewan Begg
* Description: Measures throughput by file size, for the library and for
*              raw TCP. Writes <output>/throughput.csv.
*
***************************************************************************/

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <string>
#include <vector>

#include "PerformanceSupport.hpp"

using namespace RemoteTests;

namespace
{
    /* Megabits per second: the unit link speeds are quoted in (e.g. a 1000 Mbit/s Ethernet port) */
    double megabitsPerSecond(std::size_t bytes, double seconds)
    {
        return seconds > 0.0 ? static_cast<double>(bytes) * 8.0 / 1e6 / seconds : 0.0;
    }
} // namespace

SCENARIO("Throughput by file size", "[performance][throughput]")
{
    GIVEN("the remote server")
    {
        ScratchFolder folder;
        WaitingClient client;

        WHEN("files from 1 KiB to --max-size are uploaded, downloaded and sent over raw TCP")
        {
            /* data_seconds: from the call to the last progress callback, i.e. until the
               last byte moved. seconds minus data_seconds is the verify-and-QUIT cost. */
            CsvFile csv("throughput.csv", "size_bytes,repeat,method,seconds,data_seconds,megabits_per_second");
            std::size_t failures = 0;

            std::cout << "\nThroughput (median of " << remoteOptions().repeats << ")\n";

            for (const std::size_t size : measuredSizes())
            {
                const std::string contents = makeContents(size);
                writeFile(folder.path / "throughput.bin", contents);
                std::map<std::string, std::vector<double>> rates;

                for (std::size_t repeat = 1; repeat <= remoteOptions().repeats; ++repeat)
                {
                    const TimedResult uploaded = client.deploy(folder.path / "throughput.bin", "throughput.bin");
                    const TimedResult downloaded = client.retrieve("throughput.bin", folder.path / "throughput-copy.bin");
                    const std::optional<double> raw = sendRaw(contents);

                    failures += uploaded.result.outcome == Outcome::Succeeded ? 0 : 1;
                    failures += downloaded.result.outcome == Outcome::Succeeded ? 0 : 1;
                    failures += raw.has_value() ? 0 : 1;

                    csv.row(size, repeat, "upload", uploaded.seconds, uploaded.dataSeconds,
                            megabitsPerSecond(size, uploaded.seconds));
                    csv.row(size, repeat, "download", downloaded.seconds, downloaded.dataSeconds,
                            megabitsPerSecond(size, downloaded.seconds));
                    rates["upload"].push_back(megabitsPerSecond(size, uploaded.seconds));
                    rates["download"].push_back(megabitsPerSecond(size, downloaded.seconds));

                    if (raw.has_value())
                    {
                        csv.row(size, repeat, "raw", *raw, *raw, megabitsPerSecond(size, *raw));
                        rates["raw"].push_back(megabitsPerSecond(size, *raw));
                    }
                }

                std::cout << "  " << std::setw(10) << size << " B:";
                for (const auto& [method, values] : rates)
                {
                    std::cout << "  " << method << " " << std::fixed << std::setprecision(1)
                              << Summary(values).median << " Mbit/s";
                }
                std::cout << "\n";
            }

            THEN("every transfer succeeds")
            {
                CHECK(failures == 0);
            }
        }
    }
}