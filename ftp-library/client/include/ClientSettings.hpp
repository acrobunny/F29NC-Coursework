/***************************************************************************
*
* File: ClientSettings.hpp
* Author: Ewan Begg
* Description: Settings for the client, the result of each request, and the
*              callbacks that report them.
*
***************************************************************************/

#ifndef FTP_CLIENT_CLIENT_SETTINGS_HPP
#define FTP_CLIENT_CLIENT_SETTINGS_HPP

#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include "Result.hpp"
#include "Timeouts.hpp"

namespace FTP::Client
{
    /**
    * @ingroup ClientApi
    * @brief Which server the client talks to, and its time limits.
    */
    struct ClientSettings
    {
        /** @brief Server address or host name, e.g. "192.168.0.10". */
        std::string host;

        /** @brief Server port. */
        std::uint16_t port = 2121;

        /** @brief Time limits for every connection. */
        Core::Timeouts timeouts;
    };

    /**
    * @ingroup ClientApi
    * @brief How a request ended.
    */
    enum class Outcome
    {
        Succeeded,   /**< The file was transferred and its checksum matched. */
        Interrupted, /**< The transfer stopped part-way; it can be resumed. */
        Failed,      /**< The request cannot succeed as it stands; resuming will not help. */
    };

    /**
    * @ingroup ClientApi
    * @brief The result of one deploy or retrieve request.
    */
    struct TransferResult
    {
        /** @brief How the request ended. */
        Outcome outcome;

        /** @brief Why it did not succeed; empty when it succeeded. */
        std::optional<Core::Error> error;

        /** @brief Bytes of the file in place at the destination when the request ended. */
        std::uint64_t bytesTransferred = 0;
    };

    /**
    * @ingroup ClientApi
    * @brief Called once when a request ends, on the client's worker thread.
    */
    using CompletionCallback = std::function<void(const TransferResult& result)>;

    /**
    * @ingroup ClientApi
    * @brief Called after each chunk, on the client's worker thread.
    *
    * @p totalBytes is the file's full size, or 0 if it is not known.
    */
    using TransferProgress = std::function<void(std::uint64_t bytesSoFar, std::uint64_t totalBytes)>;
} // namespace FTP::Client

#endif // FTP_CLIENT_CLIENT_SETTINGS_HPP
