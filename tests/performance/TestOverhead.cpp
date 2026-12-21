/***************************************************************************
*
* File: TestOverhead.cpp
* Author: Ewan Begg
* Description: Measures overhead in bytes: everything that crossed the
*              network interface for a transfer, against the file's own
*              size. Writes <output>/overhead.csv.
*
* The interface counters include every other packet too, so run this with
* the link otherwise quiet (an idle SSH session adds very little).
*
***************************************************************************/

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <string>
#include <thread>
#include <vector>

#include "PerformanceSupport.hpp"

using namespace RemoteTests;

namespace
{
    /* Bytes on the interface while @p transfer runs. Waits briefly afterwards so
       the last ACKs are counted too. */
    template <typename Transfer>
    std::optional<std::uint64_t> wireBytesDuring(Transfer transfer)
    {
        const std::optional<std::uint64_t> before = interfaceBytes(remoteOptions().networkInterface);
        const bool succeeded = transfer();
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        const std::optional<std::uint64_t> after = interfaceBytes(remoteOptions().networkInterface);

        std::optional<std::uint64_t> used;
        if (succeeded && before.has_value() && after.has_value())
        {
            /* On loopback every packet is counted twice, once sent and once
               received on the same interface, so halve it to match a real link */
            const std::uint64_t counted = *after - *before;
            used = remoteOptions().networkInterface == "lo" ? counted / 2 : counted;
        }
        return used;
    }
} // namespace

SCENARIO("Bytes on the wire", "[performance][overhead]")
{
    GIVEN("the remote server and readable byte counters for --interface")
    {
        if (!interfaceBytes(remoteOptions().networkInterface).has_value())
        {
            SKIP("No byte counters for interface \"" + remoteOptions().networkInterface
                 + "\"; pick one from /sys/class/net with --interface");
        }

        ScratchFolder folder;
        WaitingClient client;

        WHEN("each file size is uploaded, downloaded and sent over raw TCP")
        {
            CsvFile csv("overhead.csv", "size_bytes,repeat,method,payload_bytes,wire_bytes,overhead_bytes,overhead_percent");
            std::size_t failures = 0;

            for (const std::size_t size : measuredSizes())
            {
                const std::string contents = makeContents(size);
                writeFile(folder.path / "overhead.bin", contents);

                for (std::size_t repeat = 1; repeat <= remoteOptions().repeats; ++repeat)
                {
                    const std::vector<std::pair<std::string, std::optional<std::uint64_t>>> measured{
                        {"upload", wireBytesDuring([&]()
                        {
                            return client.deploy(folder.path / "overhead.bin", "overhead.bin").result.outcome
                                   == Outcome::Succeeded;
                        })},
                        {"download", wireBytesDuring([&]()
                        {
                            return client.retrieve("overhead.bin", folder.path / "overhead-copy.bin").result.outcome
                                   == Outcome::Succeeded;
                        })},
                        {"raw", wireBytesDuring([&]()
                        {
                            return sendRaw(contents).has_value();
                        })},
                    };

                    for (const auto& [method, wireBytes] : measured)
                    {
                        if (wireBytes.has_value())
                        {
                            const auto overhead = static_cast<double>(*wireBytes) - static_cast<double>(size);
                            csv.row(size, repeat, method, size, *wireBytes, overhead,
                                    100.0 * overhead / static_cast<double>(size));
                        }
                        else
                        {
                            failures += 1;
                        }
                    }
                }
            }

            std::cout << "\nOverhead written to " << remoteOptions().output << "/overhead.csv\n";

            THEN("every transfer succeeds")
            {
                CHECK(failures == 0);
            }
        }
    }
}