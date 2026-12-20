/***************************************************************************
*
* File: RootDirectory.cpp
* Author: Ewan Begg
* Description: The directory the server stores and serves files in, and the
*              check that keeps every file inside it.
*
***************************************************************************/

#include "RootDirectory.hpp"

#include <stdexcept>
#include <utility>

namespace FTP::Server
{
    RootDirectory::RootDirectory(std::filesystem::path directoryIn)
        : directory(std::move(directoryIn))
    {
        std::error_code ignored;
        if (!std::filesystem::is_directory(directory, ignored))
        {
            throw std::invalid_argument("RootDirectory: not an existing directory: " + directory.string());
        }
    }

    std::optional<std::filesystem::path> RootDirectory::resolve(std::string_view fileName) const
    {
        std::optional<std::filesystem::path> resolved;

        const bool isSpecialName = fileName.empty() || fileName == "." || fileName == "..";
        const bool hasSeparator = fileName.find_first_of("/\\") != std::string_view::npos;

        if (!isSpecialName && !hasSeparator)
        {
            resolved = directory / std::filesystem::path(fileName);
        }

        return resolved;
    }

    const std::filesystem::path& RootDirectory::path() const
    {
        return directory;
    }
} // namespace FTP::Server