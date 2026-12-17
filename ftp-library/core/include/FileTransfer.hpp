/***************************************************************************
*
* File: FileTransfer.hpp
* Author: Ewan Begg
* Description: File and data-connection helpers shared by client and server:
*              copying a file to or from a socket, file sizes and CRC32.
*
***************************************************************************/

#ifndef FTP_FILE_TRANSFER_HPP
#define FTP_FILE_TRANSFER_HPP

#include <cstdint>
#include <filesystem>

#include <boost/asio/ip/tcp.hpp>

#include "Result.hpp"

namespace FTP_Core
{
    /**
    * @brief Send a file's contents down a data connection.
    *
    * @param dataSocket The connected data socket.
    * @param filePath The file to send.
    * @param startOffset Byte to start from (non-zero when resuming).
    * @return Success, FileError if the file cannot be read, or SocketError.
    */
    Result<void> sendFile(boost::asio::ip::tcp::socket& dataSocket,
                          const std::filesystem::path& filePath,
                          std::uint64_t startOffset);

    /**
    * @brief Write everything received on a data connection into a file.
    *
    * Reads until the sender closes the connection.
    *
    * @param dataSocket The connected data socket.
    * @param filePath The file to write.
    * @param startOffset Byte to start writing at. Anything else keeps the first startOffset bytes
    *                    already there.
    * @return Success, FileError if the file cannot be written, or SocketError.
    */
    Result<void> receiveFile(boost::asio::ip::tcp::socket& dataSocket,
                             const std::filesystem::path& filePath,
                             std::uint64_t startOffset);

    /**
    * @brief Get a file's size in bytes.
    *
    * @param filePath The file to measure.
    * @return The size, or FileError if it does not exist.
    */
    Result<std::uint64_t> fileSize(const std::filesystem::path& filePath);

    /**
    * @brief Compute the CRC32 checksum of a whole file.
    *
    * @param filePath The file to checksum.
    * @return The checksum, or FileError if the file cannot be read.
    */
    Result<std::uint32_t> fileCrc32(const std::filesystem::path& filePath);
} // namespace FTP_Core

#endif // FTP_FILE_TRANSFER_HPP