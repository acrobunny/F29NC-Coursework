/***************************************************************************
*
* File: FileTransfer.cpp
* Author: Ewan Begg
* Description: Implementation of the shared file and data-connection helpers.
*
***************************************************************************/

#include <fstream>
#include <optional>
#include <system_error>
#include <vector>

#include <boost/asio/buffer.hpp>
#include <boost/asio/error.hpp>
#include <boost/asio/write.hpp>
#include <boost/crc.hpp>

#include "FileTransfer.hpp"

namespace FTP_Core
{
    namespace
    {
        /* Bytes moved per read/write when copying file data. */
        constexpr std::size_t CHUNK_SIZE = 64 * 1024;

        /* Build a FileError naming the file and what went wrong. */
        Error fileError(const std::string& action, const std::filesystem::path& filePath)
        {
            return Error{ErrorCode::FileError, "cannot " + action + " " + filePath.string()};
        }
    } // namespace

    Result<void> sendFile(boost::asio::ip::tcp::socket& dataSocket,
                          const std::filesystem::path& filePath,
                          std::uint64_t startOffset)
    {
        std::optional<Error> failure;
        std::ifstream input(filePath, std::ios::binary);

        if (!input)
        {
            failure = fileError("open", filePath);
        }
        else
        {
            /* When resuming, skip the bytes the receiver already has */
            input.seekg(static_cast<std::streamoff>(startOffset));
        }

        /* On the heap rather than the stack: 64 KiB is too much for a small embedded task stack */
        std::vector<char> chunk(CHUNK_SIZE);

        /* Read and send one chunk at a time so a large file never has to fit in
           memory. The stream goes false after the last chunk */
        while (!failure.has_value() && input)
        {
            input.read(chunk.data(), static_cast<std::streamsize>(chunk.size()));
            const std::size_t bytesRead = static_cast<std::size_t>(input.gcount());

            if (input.bad())
            {
                failure = fileError("read", filePath);
            }
            else if (bytesRead > 0)
            {
                boost::system::error_code errorCode;
                boost::asio::write(dataSocket, boost::asio::buffer(chunk.data(), bytesRead), errorCode);
                if (errorCode)
                {
                    failure = Error{ErrorCode::SocketError, errorCode.message()};
                }
            }
        }

        Result<void> result = failure.has_value() ? Result<void>(std::move(*failure)) : Result<void>();
        return result;
    }

    Result<void> receiveFile(boost::asio::ip::tcp::socket& dataSocket,
                             const std::filesystem::path& filePath,
                             std::uint64_t startOffset)
    {
        std::optional<Error> failure;
        std::ofstream output;

        if (startOffset == 0)
        {
            output.open(filePath, std::ios::binary | std::ios::trunc);
        }
        else
        {
            /* Resuming: cut the file to exactly startOffset bytes, in case the
               interrupted transfer left a partly written chunk beyond it, then
               append new data from there */
            std::error_code resizeError;
            std::filesystem::resize_file(filePath, startOffset, resizeError);
            if (!resizeError)
            {
                output.open(filePath, std::ios::binary | std::ios::app);
            }
        }

        if (!output)
        {
            failure = fileError("open for writing", filePath);
        }

        std::vector<char> chunk(CHUNK_SIZE);
        bool senderFinished = false;

        /* In FTP stream mode the sender closes the data connection to mark the
           end of the file, which shows up here as an eof error */

        while (!failure.has_value() && !senderFinished)
        {
            boost::system::error_code errorCode;
            const std::size_t bytesReceived = dataSocket.read_some(boost::asio::buffer(chunk), errorCode);

            if (bytesReceived > 0)
            {
                output.write(chunk.data(), static_cast<std::streamsize>(bytesReceived));
                if (!output)
                {
                    failure = fileError("write", filePath);
                }
            }

            if (!failure.has_value() && errorCode == boost::asio::error::eof)
            {
                senderFinished = true;
            }
            else if (!failure.has_value() && errorCode)
            {
                failure = Error{ErrorCode::SocketError, errorCode.message()};
            }
        }

        Result<void> result = failure.has_value() ? Result<void>(std::move(*failure)) : Result<void>();
        return result;
    }

    Result<std::uint64_t> fileSize(const std::filesystem::path& filePath)
    {
        std::error_code sizeError;
        const std::uintmax_t size = std::filesystem::file_size(filePath, sizeError);

        Result<std::uint64_t> result = sizeError
            ? Result<std::uint64_t>(fileError("get size of", filePath))
            : Result<std::uint64_t>(static_cast<std::uint64_t>(size));

        return result;
    }

    Result<std::uint32_t> fileCrc32(const std::filesystem::path& filePath)
    {
        /* boost::crc_32_type is the standard CRC-32 (as used by zip and Ethernet).
           Feeding the file through in chunks gives the same result as one pass */
        std::optional<Error> failure;
        boost::crc_32_type checksum;
        std::ifstream input(filePath, std::ios::binary);

        if (!input)
        {
            failure = fileError("open", filePath);
        }

        std::vector<char> chunk(CHUNK_SIZE);

        while (!failure.has_value() && input)
        {
            input.read(chunk.data(), static_cast<std::streamsize>(chunk.size()));
            if (input.bad())
            {
                failure = fileError("read", filePath);
            }
            else
            {
                checksum.process_bytes(chunk.data(), static_cast<std::size_t>(input.gcount()));
            }
        }

        Result<std::uint32_t> result = failure.has_value()
            ? Result<std::uint32_t>(std::move(*failure))
            : Result<std::uint32_t>(checksum.checksum());

        return result;
    }
} // namespace FTP_Core