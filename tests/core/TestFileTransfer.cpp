/***************************************************************************
*
* File: TestFileTransfer.cpp
* Author: Ewan Begg
* Description: Acceptance tests for the Core File Transfer part: data
*              connections, checksums and file sizes.
*
***************************************************************************/

#include <catch2/catch_test_macros.hpp>

#include "Checksum.hpp"
#include "DataConnection.hpp"

using namespace FTP::Core;

SCENARIO("Sending and receiving a file over a data connection", "[core][file_transfer]")
{
    GIVEN("two data connections joined together and a file larger than one chunk")
    {
        WHEN("one side sends the file and the other receives it")
        {
            THEN("the received file is identical to the original")
            {
                FAIL("Not implemented");
            }

            THEN("progress is reported, ending at the file's full size")
            {
                FAIL("Not implemented");
            }
        }
    }

    GIVEN("a file that does not exist")
    {
        WHEN("it is sent")
        {
            THEN("sending fails with FileError")
            {
                FAIL("Not implemented");
            }
        }
    }
}

SCENARIO("Resuming a receive part-way through", "[core][file_transfer][resume]")
{
    GIVEN("a partial copy holding the first part of a file")
    {
        WHEN("the rest is received from that offset")
        {
            THEN("the copy is complete and identical to the original")
            {
                FAIL("Not implemented");
            }
        }
    }

    GIVEN("a partial copy with extra half-written bytes beyond the resume offset")
    {
        WHEN("the rest is received from the offset")
        {
            THEN("the extra bytes are discarded and the copy is identical to the original")
            {
                FAIL("Not implemented");
            }
        }
    }
}

SCENARIO("A data connection that stalls", "[core][file_transfer]")
{
    GIVEN("a receiving data connection")
    {
        WHEN("the sender sends nothing for longer than the inactivity timeout")
        {
            THEN("receiving fails with TimedOut")
            {
                FAIL("Not implemented");
            }
        }
    }
}

SCENARIO("Checksums and file sizes", "[core][file_transfer][checksum]")
{
    GIVEN("a file with known contents")
    {
        WHEN("its CRC32 is computed")
        {
            THEN("it matches the standard CRC-32 of those contents")
            {
                FAIL("Not implemented");
            }
        }

        WHEN("its size is read")
        {
            THEN("it matches the number of bytes written")
            {
                FAIL("Not implemented");
            }
        }
    }

    GIVEN("a checksum with leading zero digits")
    {
        WHEN("it is formatted as hex")
        {
            THEN("it is 8 upper-case digits, zero-padded")
            {
                FAIL("Not implemented");
            }
        }
    }
}
