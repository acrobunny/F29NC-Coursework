/***************************************************************************
*
* File: Transfer.hpp
* Author: Ewan Begg
* Description: One request's FTP exchange with the server, from connecting
*              to QUIT.
*
***************************************************************************/

#ifndef FTP_CLIENT_TRANSFER_HPP
#define FTP_CLIENT_TRANSFER_HPP

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

#include <boost/asio/io_context.hpp>

#include "ClientSettings.hpp"
#include "ControlChannel.hpp"
#include "DataConnection.hpp"
#include "Result.hpp"

namespace FTP::Client
{
    /**
    * @ingroup ClientTransfer
    * @brief What one request asks for.
    */
    struct TransferRequest
    {
        /** @brief Whether the file goes to the server or comes from it. */
        enum class Direction
        {
            Deploy,   /**< Local file to the server (STOR). */
            Retrieve, /**< Server file to a local file (RETR). */
        };

        /** @brief Which way the file moves. */
        Direction direction;

        /** @brief The file on this machine. */
        std::filesystem::path localPath;

        /** @brief The file's name on the server. */
        std::string remoteName;

        /** @brief Continue from where an earlier attempt stopped. */
        bool resume = false;
    };

    /**
    * @ingroup ClientTransfer
    * @brief Carries out one request: a whole session with the server.
    *
    * Created by Client for each request and run on its worker thread. Each
    * request is its own session, so the server reports every completed
    * deploy to the device application as soon as it finishes.
    */
    class Transfer
    {
    private:
        /** @brief Runs the request's sockets. */
        boost::asio::io_context& ioContext;

        /** @brief Server and time limits. */
        const ClientSettings& settings;

        /** @brief What this transfer does. */
        TransferRequest request;

        /** @brief The control connection; empty until connected. */
        std::optional<Core::ControlChannel> channel;

        /**
        * @brief Connect to the server and wait for its 220 greeting.
        *
        * @return Success, or TimedOut, SocketError, RemoteError.
        */
        Core::Result<void> connect();

        /**
        * @brief Ask the size of the server's copy (SIZE).
        *
        * @return The size; 0 if the server does not have the file.
        */
        Core::Result<std::uint64_t> remoteSize();

        /**
        * @brief Ask for a passive data connection (PASV) and connect to it.
        *
        * @return The data connection, or an error.
        */
        Core::Result<Core::DataConnection> openDataConnection();

        /**
        * @brief Compare the server's CRC32 (XCRC) with the local file's.
        *
        * On a mismatch after a deploy, deletes the server's copy (DELE) so
        * the server never reports a corrupted file as deployed. On a
        * mismatch after a retrieve, deletes the local copy.
        *
        * @return Success, or ChecksumMismatch.
        */
        Core::Result<void> verifyChecksum();

    public:
        /**
        * @brief Prepare a transfer. Nothing is opened until run().
        *
        * @param ioContextIn Runs the request's sockets.
        * @param settingsIn Server and time limits.
        * @param requestIn What to transfer.
        */
        Transfer(boost::asio::io_context& ioContextIn, const ClientSettings& settingsIn, TransferRequest requestIn);

        /**
        * @brief Run the whole exchange: connect, transfer, verify, QUIT.
        *
        * @param onProgress Optional; called after each chunk.
        * @return The request's result. Interrupted when the error is
        *         resumable (see Core::isResumable()), otherwise Failed.
        */
        TransferResult run(const TransferProgress& onProgress);
    };
} // namespace FTP::Client

#endif // FTP_CLIENT_TRANSFER_HPP
