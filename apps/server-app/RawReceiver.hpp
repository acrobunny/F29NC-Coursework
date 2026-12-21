/***************************************************************************
*
* File: RawReceiver.hpp
* Author: Ewan Begg
* Description: A plain TCP file receiver with no protocol, used as the
*              baseline the library's performance is measured against.
*
***************************************************************************/

#ifndef FTP_APPS_RAW_RECEIVER_HPP
#define FTP_APPS_RAW_RECEIVER_HPP

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>

namespace FTP::Apps
{
    /**
    * @brief Receives files over raw TCP: each connection's bytes, until the
    *        sender closes its side, are written to one file.
    *
    * This is the "send the file down a socket" approach the library
    * replaces. When the whole file is written, the receiver closes the
    * connection, so the sender can time the transfer end to end.
    */
    class RawReceiver
    {
    private:
        /** @brief File every raw transfer is written to (replaced each time). */
        std::filesystem::path outputFile;

        /** @brief Runs the receiver's sockets on its own thread. */
        boost::asio::io_context ioContext;

        /** @brief Listens for raw connections. */
        boost::asio::ip::tcp::acceptor listener;

        /** @brief The connection being received. */
        boost::asio::ip::tcp::socket connection;

        /** @brief Where the current file is being written. */
        std::ofstream output;

        /** @brief Bytes received on the current connection. */
        std::uint64_t bytesReceived = 0;

        /** @brief Receive buffer. */
        std::array<char, 64 * 1024> buffer{};

        /** @brief Runs ioContext. */
        std::thread worker;

        /** @brief Wait for the next connection. */
        void acceptNext();

        /** @brief Read the next piece of the current connection. */
        void readNext();

    public:
        /**
        * @brief Start listening.
        *
        * @param outputFileIn File each transfer is written to.
        * @param address Address to listen on.
        * @param port Port to listen on.
        * @throws boost::system::system_error if the port cannot be opened.
        */
        RawReceiver(std::filesystem::path outputFileIn, const std::string& address, std::uint16_t port);

        /** @brief Stop listening and wait for the thread. */
        ~RawReceiver();

        RawReceiver(const RawReceiver&) = delete;
        RawReceiver& operator=(const RawReceiver&) = delete;
    };
} // namespace FTP::Apps

#endif // FTP_APPS_RAW_RECEIVER_HPP