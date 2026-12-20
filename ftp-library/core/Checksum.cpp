/***************************************************************************
*
* File: Checksum.cpp
* Author: Ewan Begg
* Description: File sizes and CRC32 checksums.
*
***************************************************************************/

#include <fstream>
#include <iomanip>
#include <optional>
#include <sstream>
#include <system_error>
#include <vector>

#include <boost/crc.hpp>

#include "Checksum.hpp"

namespace FTP::Core
{
    namespace
    {
        /* Bytes read per step when checksumming */
        constexpr std::size_t READ_CHUNK_SIZE = std::size_t{64} * 1024;
    } // namespace

    Result<std::uint64_t> fileSize(const std::filesystem::path& filePath)
    {
        std::error_code sizeError;
        const std::uintmax_t size = std::filesystem::file_size(filePath, sizeError);

        Result<std::uint64_t> result = sizeError
            ? Result<std::uint64_t>(Error{ErrorCode::FileError, "cannot get size of " + filePath.string()})
            : Result<std::uint64_t>(static_cast<std::uint64_t>(size));

        return result;
    }

    Result<std::uint32_t> fileCrc32(const std::filesystem::path& filePath)
    {
        std::optional<Error> failure;
        std::ifstream input(filePath, std::ios::binary);

        if (!input)
        {
            failure = Error{ErrorCode::FileError, "cannot open " + filePath.string()};
        }

        /* boost::crc_32_type is the standard CRC-32. Feeding the file through in
           chunks gives the same result as checksumming it in one go.*/
        boost::crc_32_type checksum;
        std::vector<char> chunk(READ_CHUNK_SIZE);

        while (!failure.has_value() && input)
        {
            input.read(chunk.data(), static_cast<std::streamsize>(chunk.size()));
            if (input.bad())
            {
                failure = Error{ErrorCode::FileError, "cannot read " + filePath.string()};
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

    std::string checksumToHex(std::uint32_t checksum)
    {
        std::ostringstream hexText;
        hexText << std::uppercase << std::hex << std::setw(8) << std::setfill('0') << checksum;
        return hexText.str();
    }
} // namespace FTP::Core