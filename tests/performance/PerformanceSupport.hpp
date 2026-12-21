/***************************************************************************
*
* File: PerformanceSupport.hpp
* Author: Ewan Begg
* Description: Helpers for the performance measurements: CSV output,
*              summary statistics, network byte counters and the raw TCP
*              baseline sender.
*
***************************************************************************/

#ifndef FTP_PERFORMANCE_SUPPORT_HPP
#define FTP_PERFORMANCE_SUPPORT_HPP

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include <boost/asio/buffer.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/read.hpp>
#include <boost/asio/write.hpp>

#include "RemoteOptions.hpp"
#include "RemoteSupport.hpp"

namespace RemoteTests
{
    /**
    * @brief One CSV file in the output folder, replaced on each run.
    */
    class CsvFile
    {
    private:
        std::ofstream output;

    public:
        /**
        * @param fileName e.g. "delay.csv".
        * @param header The column names, comma separated.
        */
        CsvFile(const std::string& fileName, const std::string& header)
        {
            std::filesystem::create_directories(remoteOptions().output);
            output.open(std::filesystem::path(remoteOptions().output) / fileName, std::ios::trunc);
            output << header << "\n";
        }

        /** @brief Write one row; each value is streamed as-is. */
        template <typename... Values>
        void row(const Values&... values)
        {
            std::ostringstream line;
            line << std::setprecision(9);
            bool first = true;
            ((line << (first ? "" : ",") << values, first = false), ...);
            output << line.str() << "\n" << std::flush;
        }
    };

    /**
    * @brief Median and 95th percentile of some timings.
    */
    struct Summary
    {
        double median = 0.0;
        double percentile95 = 0.0;

        explicit Summary(std::vector<double> values)
        {
            if (!values.empty())
            {
                std::sort(values.begin(), values.end());
                median = values[values.size() / 2];
                percentile95 = values[std::min(values.size() - 1, (values.size() * 95) / 100)];
            }
        }
    };

    /**
    * @brief Bytes received plus sent on a network interface so far, from
    *        /sys/class/net/<name>/statistics. Includes every header (Ethernet,
    *        IP, TCP) and every ACK, so it is what actually crossed the link.
    *
    * @return The count, or nothing if the interface's counters cannot be read.
    */
    inline std::optional<std::uint64_t> interfaceBytes(const std::string& interfaceName)
    {
        const std::filesystem::path statistics = std::filesystem::path("/sys/class/net") / interfaceName / "statistics";
        std::ifstream received(statistics / "rx_bytes");
        std::ifstream sent(statistics / "tx_bytes");
        std::uint64_t receivedBytes = 0;
        std::uint64_t sentBytes = 0;

        std::optional<std::uint64_t> total;
        if ((received >> receivedBytes) && (sent >> sentBytes))
        {
            total = receivedBytes + sentBytes;
        }
        return total;
    }

    /**
    * @brief Send a file over plain TCP to the server app's raw receiver: the
    *        "file down a socket" approach the library replaces.
    *
    * Times from connecting until the receiver closes the connection, which it
    * does once the whole file is written.
    *
    * @return Seconds taken, or nothing if the transfer failed.
    */
    inline std::optional<double> sendRaw(const std::string& contents)
    {
        using boost::asio::ip::tcp;
        std::optional<double> seconds;
        boost::asio::io_context context;
        tcp::socket socket(context);
        boost::system::error_code errorCode;

        const Clock::time_point started = Clock::now();
        socket.connect(tcp::endpoint(boost::asio::ip::make_address(remoteOptions().host), remoteOptions().rawPort),
                       errorCode);
        if (!errorCode)
        {
            boost::asio::write(socket, boost::asio::buffer(contents), errorCode);
        }
        if (!errorCode)
        {
            /* Tell the receiver the file is complete, then wait for it to close in reply */
            socket.shutdown(tcp::socket::shutdown_send, errorCode);
            std::array<char, 64> discard{};
            boost::system::error_code endOfFile;
            boost::asio::read(socket, boost::asio::buffer(discard), endOfFile);
            seconds = std::chrono::duration<double>(Clock::now() - started).count();
        }
        return seconds;
    }

    /**
    * @brief File sizes to measure: powers of 4 from 1 KiB up to --max-size MiB.
    */
    inline std::vector<std::size_t> measuredSizes()
    {
        const std::size_t largest = remoteOptions().maxSizeMiB * 1024 * 1024;
        std::vector<std::size_t> sizes;
        for (std::size_t size = 1024; size <= largest; size *= 4)
        {
            sizes.push_back(size);
        }
        return sizes;
    }

    /** @brief Print one summary line, e.g. for the console during a run. */
    inline void printSummary(const std::string& label, const Summary& summary, const std::string& unit, double scale)
    {
        std::cout << std::left << std::setw(28) << label << std::right << std::fixed << std::setprecision(3)
                  << " median " << std::setw(10) << summary.median * scale << " " << unit
                  << "   p95 " << std::setw(10) << summary.percentile95 * scale << " " << unit << "\n";
    }
} // namespace RemoteTests

#endif // FTP_PERFORMANCE_SUPPORT_HPP