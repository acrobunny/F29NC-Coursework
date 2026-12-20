/***************************************************************************
*
* File: CoreTestSupport.hpp
* Author: Ewan Begg
* Description: Helpers shared by the Core tests: connected socket pairs and
*              temporary folders.
*
***************************************************************************/

#ifndef FTP_CORE_TEST_SUPPORT_HPP
#define FTP_CORE_TEST_SUPPORT_HPP

#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <string>

#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>

namespace CoreTestSupport
{
    using boost::asio::ip::tcp;

    /**
    * @brief Two connected sockets over 127.0.0.1, each on its own io_context.
    *
    * Separate io_contexts let the two ends run on different threads.
    */
    struct SocketPair
    {
        boost::asio::io_context firstContext;
        boost::asio::io_context secondContext;
        tcp::socket first{firstContext};
        tcp::socket second{secondContext};

        /**
        * @brief Connect the pair.
        *
        * connect() completes as soon as the OS queues the connection, so the
        * accept can follow on the same thread.
        */
        SocketPair()
        {
            tcp::acceptor acceptor(firstContext, tcp::endpoint(boost::asio::ip::make_address("127.0.0.1"), 0));
            second.connect(acceptor.local_endpoint());
            acceptor.accept(first);
        }
    };

    /**
    * @brief An empty temporary folder, deleted with everything in it at the end.
    */
    struct TemporaryFolder
    {
        std::filesystem::path path =
            std::filesystem::temp_directory_path() / ("ftp-core-test-" + std::to_string(std::random_device{}()));

        TemporaryFolder()
        {
            std::filesystem::create_directories(path);
        }

        ~TemporaryFolder()
        {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    };

    /**
    * @brief Write bytes to a file, replacing it.
    */
    inline void writeFile(const std::filesystem::path& filePath, const std::string& contents)
    {
        std::ofstream(filePath, std::ios::binary) << contents;
    }

    /**
    * @brief Read a whole file.
    */
    inline std::string readFile(const std::filesystem::path& filePath)
    {
        std::ifstream input(filePath, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), {});
    }

    /**
    * @brief Predictable test data of the given size.
    */
    inline std::string makeContents(std::size_t size)
    {
        std::string contents(size, '\0');
        for (std::size_t index = 0; index < size; ++index)
        {
            contents[index] = static_cast<char>((index * 31 + 7) % 251);
        }
        return contents;
    }
} // namespace CoreTestSupport

#endif // FTP_CORE_TEST_SUPPORT_HPP