/***************************************************************************
*
* File: Client.hpp
* Author: Ewan Begg
* Description: FTP client role. Uploads and downloads files to the
*              library's own server, with resume and CRC32 verification.
*
***************************************************************************/

#ifndef FTP_CLIENT_HPP
#define FTP_CLIENT_HPP

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>

#include "ControlChannel.hpp"
#include "Reply.hpp"
#include "Result.hpp"

namespace FTP_Client
{
    /**
    * @brief Connects to an FTP server and transfers files.
    *
    * Every transfer ends with a CRC32 check (XCRC): the server's checksum
    * of its copy must match the client's checksum of its own copy, or the
    * transfer reports ChecksumMismatch.
    */
    class Client
    {
    private:
        /** @brief Runs the client's sockets. */
        boost::asio::io_context& ioContext;

        /** @brief The control connection; empty until connect() succeeds. */
        std::optional<FTP_Core::ControlChannel> channel;

        /**
        * @brief Send a command and read the reply.
        *
        * @param action The command, e.g. "SIZE".
        * @param argument The command's argument; may be empty.
        * @return The reply, or an error if the connection fails.
        */
        FTP_Core::Result<FTP_Core::Reply> sendCommand(const std::string& action, const std::string& argument);

        /**
        * @brief Send a command and check the reply code is the expected one.
        *
        * @param action The command.
        * @param argument The command's argument; may be empty.
        * @param expectedCode The code that means success, e.g. 350.
        * @return The reply, or RemoteError if the code was different.
        */
        FTP_Core::Result<FTP_Core::Reply> expectReply(const std::string& action, const std::string& argument,
                                                      int expectedCode);

        /**
        * @brief Ask for a passive data connection (PASV) and connect to it.
        *
        * @return The connected data socket, or an error.
        */
        FTP_Core::Result<boost::asio::ip::tcp::socket> openDataConnection();

        /**
        * @brief Run a STOR or RETR, starting at an offset.
        *
        * @param action "STOR" or "RETR".
        * @param localPath The local file.
        * @param remoteName The file's name on the server.
        * @param startOffset Byte to start from; 0 for a full transfer.
        * @return Success or an error.
        */
        FTP_Core::Result<void> transfer(const std::string& action, const std::filesystem::path& localPath,
                                        const std::string& remoteName, std::uint64_t startOffset);

        /**
        * @brief Check the server's copy of a file has the same CRC32 as ours.
        *
        * @param localPath The local copy.
        * @param remoteName The server's copy.
        * @return Success, or ChecksumMismatch.
        */
        FTP_Core::Result<void> verifyChecksum(const std::filesystem::path& localPath,
                                              const std::string& remoteName);

        /**
        * @brief Ask the server for a file's size.
        *
        * @param remoteName The file on the server.
        * @return The size, or 0 if the server does not have the file.
        */
        std::uint64_t remoteSizeOrZero(const std::string& remoteName);

    public:
        /**
        * @brief Create a client that is not yet connected.
        *
        * @param ioContextIn Runs the client's sockets.
        */
        explicit Client(boost::asio::io_context& ioContextIn);

        /**
        * @brief Connect to a server and wait for its greeting.
        *
        * @param host Server address.
        * @param port Server port.
        * @return Success or an error.
        */
        FTP_Core::Result<void> connect(const std::string& host, std::uint16_t port);

        /**
        * @brief Upload a whole file, replacing any copy on the server.
        *
        * @param localPath The file to send.
        * @param remoteName The name to store it under.
        * @return Success, or an error.
        */
        FTP_Core::Result<void> upload(const std::filesystem::path& localPath, const std::string& remoteName);

        /**
        * @brief Finish an upload that was interrupted.
        *
        * Asks the server how much it already has and sends only the rest.
        *
        * @param localPath The file to send.
        * @param remoteName The name it is stored under.
        * @return Success, or an error.
        */
        FTP_Core::Result<void> resumeUpload(const std::filesystem::path& localPath, const std::string& remoteName);

        /**
        * @brief Download a file.
        *
        * @param remoteName The file on the server.
        * @param localPath Where to save it.
        * @return Success, or an error.
        */
        FTP_Core::Result<void> download(const std::string& remoteName, const std::filesystem::path& localPath);

        /**
        * @brief Finish a download that was interrupted.
        *
        * Keeps the bytes already saved locally and fetches only the rest.
        *
        * @param remoteName The file on the server.
        * @param localPath The partly downloaded local file.
        * @return Success, or an error.
        */
        FTP_Core::Result<void> resumeDownload(const std::string& remoteName, const std::filesystem::path& localPath);

        /**
        * @brief End the session.
        *
        * @return Success or an error.
        */
        FTP_Core::Result<void> quit();
    };
} // namespace FTP_Client

#endif // FTP_CLIENT_HPP
