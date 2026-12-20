/***************************************************************************
*
* File: Checksum.hpp
* Author: Ewan Begg
* Description: File sizes and CRC32 checksums, used for resuming and for
*              verifying transfers.
*
***************************************************************************/

#ifndef FTP_CORE_CHECKSUM_HPP
#define FTP_CORE_CHECKSUM_HPP

#include <cstdint>
#include <filesystem>
#include <string>

#include "Result.hpp"

namespace FTP::Core
{
    /**
    * @ingroup CoreFileTransfer
    * @brief Get a file's size in bytes.
    *
    * Used when resuming: the size of the partial copy is where the
    * interrupted transfer stopped.
    *
    * @param filePath The file to measure.
    * @return The size, or FileError if the file does not exist.
    */
    Result<std::uint64_t> fileSize(const std::filesystem::path& filePath);

    /**
    * @ingroup CoreFileTransfer
    * @brief Compute the standard CRC-32 of a whole file.
    *
    * The file is read in chunks, so memory use stays the same whatever the
    * file size.
    *
    * @param filePath The file to checksum.
    * @return The checksum, or FileError if the file cannot be read.
    */
    Result<std::uint32_t> fileCrc32(const std::filesystem::path& filePath);

    /**
    * @ingroup CoreFileTransfer
    * @brief Format a CRC32 the way XCRC sends it: 8 upper-case hex digits.
    *
    * Both roles use this, so the same checksum always produces the same text.
    *
    * @param checksum The checksum, e.g. 0x1A2B3C4D.
    * @return The text, e.g. "1A2B3C4D".
    */
    std::string checksumToHex(std::uint32_t checksum);
} // namespace FTP::Core

#endif // FTP_CORE_CHECKSUM_HPP
