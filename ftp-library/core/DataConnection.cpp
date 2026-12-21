/***************************************************************************
*
* File: DataConnection.cpp
* Author: Ewan Begg
* Description: The FTP data connection: one file's bytes in one direction,
*              with an inactivity time limit.
*
***************************************************************************/

#include <fstream>
#include <optional>
#include <stdexcept>
#include <system_error>
#include <utility>
#include <vector>

#include <boost/asio/buffer.hpp>
#include <boost/asio/write.hpp>

#include "DataConnection.hpp"
#include "TimedOperation.hpp"

namespace FTP::Core
{
    DataConnection::DataConnection(boost::asio::ip::tcp::socket connectedSocket, Timeouts timeoutsIn)
        : socket(std::move(connectedSocket)), timeouts(timeoutsIn)
    {
        if (!socket.is_open())
        {
            throw std::invalid_argument("DataConnection requires an open socket");
        }

        /* Send the last, part-filled chunk straight away rather than waiting for
           an ACK (Nagle's algorithm). A failure only costs speed, so it is ignored. */
        boost::system::error_code ignored;
        socket.set_option(boost::asio::ip::tcp::no_delay(true), ignored);
    }

    Result<void> DataConnection::sendFile(const std::filesystem::path& filePath,
                                          std::uint64_t startOffset,
                                          const ProgressCallback& onProgress)
    {
        std::optional<Error> failure;
        std::ifstream input(filePath, std::ios::binary);

        if (!input)
        {
            failure = Error{ErrorCode::FileError, "cannot open " + filePath.string()};
        }
        else
        {
            /* When resuming, skip the bytes the receiver already has */
            input.seekg(static_cast<std::streamoff>(startOffset));
        }

        std::vector<char> chunk(CHUNK_SIZE);
        std::uint64_t bytesSoFar = startOffset;

        /* One chunk at a time, so a large file never has to fit in memory. The
           stream turns false after the last (possibly partial) chunk */
        while (!failure.has_value() && input)
        {
            input.read(chunk.data(), static_cast<std::streamsize>(chunk.size()));
            const std::size_t bytesRead = static_cast<std::size_t>(input.gcount());

            if (input.bad())
            {
                failure = Error{ErrorCode::FileError, "cannot read " + filePath.string()};
            }
            else if (bytesRead > 0)
            {
                std::size_t bytesSent = 0;
                const boost::system::error_code errorCode = Detail::runWithTimeout(socket, timeouts.inactivity,
                [this, &chunk, bytesRead](auto handler)
                {
                    boost::asio::async_write(socket, boost::asio::buffer(chunk.data(), bytesRead), handler);
                }, bytesSent);

                if (errorCode)
                {
                    failure = Detail::toError(errorCode);
                }
                else
                {
                    bytesSoFar += bytesSent;
                    if (onProgress)
                    {
                        onProgress(bytesSoFar);
                    }
                }
            }
        }

        /* Closing the connection is what tells the receiver the file is complete */
        boost::system::error_code ignored;
        socket.shutdown(boost::asio::ip::tcp::socket::shutdown_both, ignored);
        socket.close(ignored);

        Result<void> result = failure.has_value() ? Result<void>(std::move(*failure)) : Result<void>();
        return result;
    }

    Result<void> DataConnection::receiveFile(const std::filesystem::path& filePath,
                                             std::uint64_t startOffset,
                                             const ProgressCallback& onProgress)
    {
        std::optional<Error> failure;
        std::ofstream output;

        if (startOffset == 0)
        {
            output.open(filePath, std::ios::binary | std::ios::trunc);
        }
        else
        {
            /* Resuming: cut the partial file to exactly startOffset bytes, dropping any
               half-written chunk from the interrupted attempt, then append from there */
            std::error_code resizeError;
            std::filesystem::resize_file(filePath, startOffset, resizeError);
            if (!resizeError)
            {
                output.open(filePath, std::ios::binary | std::ios::app);
            }
        }

        if (!output)
        {
            failure = Error{ErrorCode::FileError, "cannot open " + filePath.string() + " for writing"};
        }

        std::vector<char> chunk(CHUNK_SIZE);
        std::uint64_t bytesSoFar = startOffset;
        bool senderFinished = false;

        /* The sender marks the end of the file by closing the connection, which
           arrives here as end-of-file */
        while (!failure.has_value() && !senderFinished)
        {
            std::size_t bytesReceived = 0;
            const boost::system::error_code errorCode = Detail::runWithTimeout(socket, timeouts.inactivity,
            [this, &chunk](auto handler)
            {
                socket.async_read_some(boost::asio::buffer(chunk), handler);
            }, bytesReceived);

            if (bytesReceived > 0)
            {
                output.write(chunk.data(), static_cast<std::streamsize>(bytesReceived));
                if (!output)
                {
                    failure = Error{ErrorCode::FileError, "cannot write " + filePath.string()};
                }
                else
                {
                    bytesSoFar += bytesReceived;
                    if (onProgress)
                    {
                        onProgress(bytesSoFar);
                    }
                }
            }

            if (!failure.has_value() && errorCode == boost::asio::error::eof)
            {
                senderFinished = true;
            }
            else if (!failure.has_value() && errorCode)
            {
                failure = Detail::toError(errorCode);
            }
        }

        boost::system::error_code ignored;
        socket.close(ignored);

        Result<void> result = failure.has_value() ? Result<void>(std::move(*failure)) : Result<void>();
        return result;
    }
} // namespace FTP::Core