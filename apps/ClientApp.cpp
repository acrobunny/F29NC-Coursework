/***************************************************************************
*
* File: ClientApp.cpp
* Author: Ewan Begg
* Description: Example program that uploads or downloads one file.
*
* Usage: ftp_client_app <host> <port> <action> <local-file> <remote-name>
*   action is one of: upload, download, resume-upload, resume-download
*   e.g. ftp_client_app 127.0.0.1 2121 upload file.bin file.bin
*
***************************************************************************/

#include <cstdint>
#include <iostream>
#include <string>

#include <boost/asio/io_context.hpp>

#include "Client.hpp"

namespace
{
    /**
    * @brief Run the requested action on a connected client.
    *
    * @param client The connected client.
    * @param action upload, download, resume-upload or resume-download.
    * @param localFile The local file.
    * @param remoteName The file's name on the server.
    * @return The action's result.
    */
    FTP_Core::Result<void> runAction(FTP_Client::Client& client, const std::string& action,
                                     const std::string& localFile, const std::string& remoteName)
    {
        FTP_Core::Result<void> result =
            FTP_Core::Error{FTP_Core::ErrorCode::Malformed, "unknown action: " + action};

        if (action == "upload")
        {
            result = client.upload(localFile, remoteName);
        }
        else if (action == "download")
        {
            result = client.download(remoteName, localFile);
        }
        else if (action == "resume-upload")
        {
            result = client.resumeUpload(localFile, remoteName);
        }
        else if (action == "resume-download")
        {
            result = client.resumeDownload(remoteName, localFile);
        }

        return result;
    }
} // namespace

/**
* @brief Connect, run one transfer, report the outcome, and quit.
*
* @param argumentCount Number of command-line arguments.
* @param arguments host, port, action, local file, remote name.
* @return 0 if the transfer succeeded and the checksums matched, else 1.
*/
int main(int argumentCount, char* arguments[])
{
    int exitCode = 1;

    if (argumentCount != 6)
    {
        std::cerr << "Usage: " << arguments[0]
                  << " <host> <port> <upload|download|resume-upload|resume-download>"
                  << " <local-file> <remote-name>\n";
    }
    else
    {
        boost::asio::io_context ioContext;
        FTP_Client::Client client(ioContext);
        const std::uint16_t port = static_cast<std::uint16_t>(std::stoul(arguments[2]));

        FTP_Core::Result<void> result = client.connect(arguments[1], port);
        if (result.ok())
        {
            result = runAction(client, arguments[3], arguments[4], arguments[5]);
            static_cast<void>(client.quit());
        }

        if (result.ok())
        {
            std::cout << "Done: " << arguments[3] << " succeeded, checksum verified\n";
            exitCode = 0;
        }
        else
        {
            std::cerr << "Failed (" << FTP_Core::toString(result.error().code) << "): "
                      << result.error().message << "\n";
        }
    }

    return exitCode;
}
