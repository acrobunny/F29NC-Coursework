/***************************************************************************
*
* File: DataConnection.hpp
* Author: Ewan Begg
* Description: The FTP data connection: moves one file's bytes in one
*              direction, then closes.
*
***************************************************************************/

#ifndef FTP_CORE_DATA_CONNECTION_HPP
#define FTP_CORE_DATA_CONNECTION_HPP

#include <cstdint>
#include <filesystem>
#include <functional>

#include <boost/asio/ip/tcp.hpp>

#include "Result.hpp"
#include "Timeouts.hpp"

namespace FTP::Core
{
    /**
    * @ingroup CoreFileTransfer
    * @brief Called after each chunk of a file is sent or received.
    *
    * The argument is the position in the file so far, in bytes, including
    * any part skipped by resuming.
    */
    using ProgressCallback = std::function<void(std::uint64_t bytesSoFar)>;

    /**
    * @ingroup CoreFileTransfer
    * @brief A data connection, used for exactly one file transfer.
    *
    * The file is moved in fixed-size chunks, so memory use stays the same
    * whatever the file size. In FTP stream mode the sender marks the end of
    * the file by closing the connection, so a DataConnection cannot be
    * reused after a transfer.
    *
    * Each read and write is limited by Timeouts::inactivity, so a stalled
    * transfer fails with ErrorCode::TimedOut (resumable) instead of hanging.
    */
    class DataConnection
    {
    private:
        /** @brief The connected data socket. */
        boost::asio::ip::tcp::socket socket;

        /** @brief Time limits for reads and writes. */
        Timeouts timeouts;

    public:
        /** @brief Bytes moved per read or write. */
        static constexpr std::size_t CHUNK_SIZE = std::size_t{64} * 1024;

        /**
        * @brief Take ownership of a connected socket.
        *
        * @param connectedSocket The connected data socket.
        * @param timeoutsIn Time limits for reads and writes.
        * @throws std::invalid_argument if @p connectedSocket is not open.
        */
        DataConnection(boost::asio::ip::tcp::socket connectedSocket, Timeouts timeoutsIn);

        /**
        * @brief Send a file, then close the connection to mark its end.
        *
        * @param filePath The file to send.
        * @param startOffset Byte to start from; non-zero when resuming.
        * @param onProgress Optional; called after each chunk.
        * @return Success; FileError if the file cannot be read; or
        *         TimedOut, ConnectionClosed, SocketError.
        */
        Result<void> sendFile(const std::filesystem::path& filePath,
                              std::uint64_t startOffset,
                              const ProgressCallback& onProgress = {});

        /**
        * @brief Receive a file until the sender closes the connection.
        *
        * When resuming, the existing file is first cut to exactly
        * @p startOffset bytes, then the new data is appended from there.
        *
        * @param filePath The file to write.
        * @param startOffset 0 creates or replaces the file; anything else
        *                    keeps the first @p startOffset bytes (resuming).
        * @param onProgress Optional; called after each chunk.
        * @return Success; FileError if the file cannot be written; or
        *         TimedOut, SocketError.
        */
        Result<void> receiveFile(const std::filesystem::path& filePath,
                                 std::uint64_t startOffset,
                                 const ProgressCallback& onProgress = {});
    };
} // namespace FTP::Core

#endif // FTP_CORE_DATA_CONNECTION_HPP
