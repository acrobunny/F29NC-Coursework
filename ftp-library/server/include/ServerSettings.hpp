/***************************************************************************
*
* File: ServerSettings.hpp
* Author: Ewan Begg
* Description: Settings for the server, and the report it gives the device
*              application when a session completes.
*
***************************************************************************/

#ifndef FTP_SERVER_SERVER_SETTINGS_HPP
#define FTP_SERVER_SERVER_SETTINGS_HPP

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include <boost/asio/ip/address.hpp>

#include "Timeouts.hpp"

namespace FTP::Server
{
    /**
    * @ingroup ServerApi
    * @brief Everything the server needs to know before it starts.
    */
    struct ServerSettings
    {
        /** @brief Address to listen on: "0.0.0.0" for every interface. */
        std::string address = "0.0.0.0";

        /** @brief Port to listen on, or 0 to let the operating system choose. */
        std::uint16_t port = 2121;

        /** @brief Directory every file is stored in and served from. */
        std::filesystem::path rootDirectory;

        /** @brief Time limits for every connection. */
        Core::Timeouts timeouts;
    };

    /**
    * @ingroup ServerApi
    * @brief What happened in a session that ended cleanly with QUIT.
    */
    struct SessionReport
    {
        /** @brief Address of the client that ran the session. */
        boost::asio::ip::address clientAddress;

        /**
        * @brief Files deployed during the session, complete and verified.
        *
        * Files the client deleted because their checksum did not match are
        * not listed. May be empty.
        */
        std::vector<std::string> deployedFiles;
    };

    /**
    * @ingroup ServerApi
    * @brief Called when a session ends cleanly with QUIT.
    *
    * Runs on the server's worker thread, so keep it short: for example,
    * pass the report to the device application's own queue.
    */
    using SessionCompleteCallback = std::function<void(const SessionReport& report)>;
} // namespace FTP::Server

#endif // FTP_SERVER_SERVER_SETTINGS_HPP
