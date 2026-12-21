/***************************************************************************
*
* File: RemoteOptions.hpp
* Author: Ewan Begg
* Description: Command line options for the tests that run against a
*              remote server.
*
***************************************************************************/

#ifndef FTP_REMOTE_OPTIONS_HPP
#define FTP_REMOTE_OPTIONS_HPP

#include <cstddef>
#include <cstdint>
#include <string>

#ifndef FTP_TEST_DEFAULT_HOST
#define FTP_TEST_DEFAULT_HOST "127.0.0.1"
#endif

#ifndef FTP_TEST_DEFAULT_PORT
#define FTP_TEST_DEFAULT_PORT 2121
#endif

namespace RemoteTests
{
    /**
    * @brief Where the remote server is, and how much to measure.
    *
    * Filled in from the command line by RemoteMain.cpp before any test runs.
    */
    struct RemoteOptions
    {
        /** @brief The server's address (--host). */
        std::string host = FTP_TEST_DEFAULT_HOST;

        /** @brief The server's FTP port (--port). */
        std::uint16_t port = FTP_TEST_DEFAULT_PORT;

        /** @brief The server app's raw TCP baseline port (--raw-port). */
        std::uint16_t rawPort = 2122;

        /** @brief Folder the measurement CSV files are written to (--output). */
        std::string output = "results";

        /** @brief Repeats for the delay measurement (--runs). */
        std::size_t runs = 30;

        /** @brief Repeats for each throughput and overhead size (--repeats). */
        std::size_t repeats = 3;

        /** @brief Largest file size measured, in MiB (--max-size). */
        std::size_t maxSizeMiB = 64;

        /** @brief Network interface whose byte counters are read (--interface). */
        std::string networkInterface = "eth0";
    };

    /**
    * @brief The options for this run.
    */
    RemoteOptions& remoteOptions();
} // namespace RemoteTests

#endif // FTP_REMOTE_OPTIONS_HPP