/***************************************************************************
*
* File: RootDirectory.hpp
* Author: Ewan Begg
* Description: The directory the server stores and serves files in, and the
*              check that keeps every file inside it.
*
***************************************************************************/

#ifndef FTP_SERVER_ROOT_DIRECTORY_HPP
#define FTP_SERVER_ROOT_DIRECTORY_HPP

#include <filesystem>
#include <optional>
#include <string_view>

namespace FTP::Server
{
    /**
    * @ingroup ServerFileAccess
    * @brief The only directory the server reads from or writes to.
    *
    * Every file name from a client goes through resolve() before it is
    * used. Only plain names are allowed, so a client can never reach a file
    * outside this directory.
    */
    class RootDirectory
    {
    private:
        /** @brief The directory's path. */
        std::filesystem::path directory;

    public:
        /**
        * @brief Use an existing directory as the root.
        *
        * @param directoryIn The directory.
        * @throws std::invalid_argument if @p directoryIn is not an existing directory.
        */
        explicit RootDirectory(std::filesystem::path directoryIn);

        /**
        * @brief Map a client's file name to a path inside the root.
        *
        * @param fileName The name the client sent, e.g. "firmware.bin".
        * @return The full path, or `std::nullopt` if the name is empty, is
        *         "." or "..", contains a directory, or is an absolute path.
        */
        std::optional<std::filesystem::path> resolve(std::string_view fileName) const;

        /**
        * @brief The root directory's path.
        *
        * @return The path.
        */
        const std::filesystem::path& path() const;
    };
} // namespace FTP::Server

#endif // FTP_SERVER_ROOT_DIRECTORY_HPP
