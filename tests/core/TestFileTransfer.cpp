/***************************************************************************
*
* File: TestFileTransfer.cpp
* Author: Ewan Begg
* Description: Acceptance tests for the Core File Transfer part: data
*              connections, checksums and file sizes.
*
***************************************************************************/

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cstdint>
#include <string>
#include <thread>

#include "Checksum.hpp"
#include "CoreTestSupport.hpp"
#include "DataConnection.hpp"

using namespace FTP::Core;
using namespace CoreTestSupport;

namespace
{
    /* Several chunks' worth, with a partial last chunk */
    const std::string FILE_CONTENTS = makeContents(3 * DataConnection::CHUNK_SIZE + 1234);

    /* Where an "interrupted" transfer is pretended to have stopped */
    constexpr std::uint64_t INTERRUPTED_AT = DataConnection::CHUNK_SIZE + 99;

    /*
     * Send one file from the first socket of a pair and receive it on the
     * second. The receiver runs on its own thread, as a real peer would, so
     * neither side waits for the other.
     */
    Result<void> sendAndReceive(const std::filesystem::path& source, const std::filesystem::path& destination,
                                std::uint64_t startOffset, std::uint64_t& lastProgress)
    {
        SocketPair sockets;
        DataConnection sender(std::move(sockets.first), Timeouts{});
        DataConnection receiver(std::move(sockets.second), Timeouts{});
        Result<void> received = Error{ErrorCode::SocketError, "receiver did not run"};

        std::thread receiverThread([&]()
        {
            received = receiver.receiveFile(destination, startOffset);
        });

        const Result<void> sent = sender.sendFile(source, startOffset,
        [&lastProgress](std::uint64_t bytesSoFar)
        {
            lastProgress = bytesSoFar;
        });

        receiverThread.join();
        return sent.ok() ? received : sent;
    }
} // namespace

SCENARIO("Sending and receiving a file over a data connection", "[core][file_transfer]")
{
    GIVEN("two data connections joined together and a file larger than one chunk")
    {
        TemporaryFolder folder;
        writeFile(folder.path / "source.bin", FILE_CONTENTS);

        WHEN("one side sends the file and the other receives it")
        {
            std::uint64_t lastProgress = 0;
            const Result<void> result = sendAndReceive(folder.path / "source.bin", folder.path / "copy.bin", 0, lastProgress);

            THEN("the received file is identical to the original")
            {
                REQUIRE(result.ok());
                CHECK(readFile(folder.path / "copy.bin") == FILE_CONTENTS);
            }

            THEN("progress is reported, ending at the file's full size")
            {
                CHECK(lastProgress == FILE_CONTENTS.size());
            }
        }
    }

    GIVEN("a file that does not exist")
    {
        TemporaryFolder folder;
        SocketPair sockets;
        DataConnection sender(std::move(sockets.first), Timeouts{});

        WHEN("it is sent")
        {
            const Result<void> sent = sender.sendFile(folder.path / "missing.bin", 0);

            THEN("sending fails with FileError")
            {
                REQUIRE_FALSE(sent.ok());
                CHECK(sent.error().code == ErrorCode::FileError);
            }
        }
    }
}

SCENARIO("Resuming a receive part-way through", "[core][file_transfer][resume]")
{
    GIVEN("a partial copy holding the first part of a file")
    {
        TemporaryFolder folder;
        writeFile(folder.path / "source.bin", FILE_CONTENTS);
        writeFile(folder.path / "copy.bin", FILE_CONTENTS.substr(0, INTERRUPTED_AT));

        WHEN("the rest is received from that offset")
        {
            std::uint64_t lastProgress = 0;
            const Result<void> result = sendAndReceive(folder.path / "source.bin", folder.path / "copy.bin",
                                                       INTERRUPTED_AT, lastProgress);

            THEN("the copy is complete and identical to the original")
            {
                REQUIRE(result.ok());
                CHECK(readFile(folder.path / "copy.bin") == FILE_CONTENTS);
            }
        }
    }

    GIVEN("a partial copy with extra half-written bytes beyond the resume offset")
    {
        TemporaryFolder folder;
        writeFile(folder.path / "source.bin", FILE_CONTENTS);
        writeFile(folder.path / "copy.bin", FILE_CONTENTS.substr(0, INTERRUPTED_AT) + "half-written junk");

        WHEN("the rest is received from the offset")
        {
            std::uint64_t lastProgress = 0;
            const Result<void> result = sendAndReceive(folder.path / "source.bin", folder.path / "copy.bin",
                                                       INTERRUPTED_AT, lastProgress);

            THEN("the extra bytes are discarded and the copy is identical to the original")
            {
                REQUIRE(result.ok());
                CHECK(readFile(folder.path / "copy.bin") == FILE_CONTENTS);
            }
        }
    }
}

SCENARIO("A data connection that stalls", "[core][file_transfer]")
{
    GIVEN("a receiving data connection")
    {
        TemporaryFolder folder;
        SocketPair sockets;
        Timeouts shortTimeouts;
        shortTimeouts.inactivity = std::chrono::milliseconds(200);
        DataConnection receiver(std::move(sockets.second), shortTimeouts);

        WHEN("the sender sends nothing for longer than the inactivity timeout")
        {
            const auto started = std::chrono::steady_clock::now();
            const Result<void> received = receiver.receiveFile(folder.path / "copy.bin", 0);
            const auto waited = std::chrono::steady_clock::now() - started;

            THEN("receiving fails with TimedOut")
            {
                REQUIRE_FALSE(received.ok());
                CHECK(received.error().code == ErrorCode::TimedOut);
                CHECK(isResumable(received.error().code));
                CHECK(waited < std::chrono::seconds(2));
            }
        }
    }
}

SCENARIO("Checksums and file sizes", "[core][file_transfer][checksum]")
{
    GIVEN("a file with known contents")
    {
        TemporaryFolder folder;
        writeFile(folder.path / "known.txt", "123456789");

        WHEN("its CRC32 is computed")
        {
            const Result<std::uint32_t> checksum = fileCrc32(folder.path / "known.txt");

            THEN("it matches the standard CRC-32 of those contents")
            {
                REQUIRE(checksum.ok());
                CHECK(checksum.value() == 0xCBF43926);
            }
        }

        WHEN("its size is read")
        {
            const Result<std::uint64_t> size = fileSize(folder.path / "known.txt");

            THEN("it matches the number of bytes written")
            {
                REQUIRE(size.ok());
                CHECK(size.value() == 9);
            }
        }
    }

    GIVEN("a checksum with leading zero digits")
    {
        const std::uint32_t checksum = 0x0000ABCD;

        WHEN("it is formatted as hex")
        {
            const std::string text = checksumToHex(checksum);

            THEN("it is 8 upper-case digits, zero-padded")
            {
                CHECK(text == "0000ABCD");
            }
        }
    }
}