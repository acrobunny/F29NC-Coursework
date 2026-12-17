/***************************************************************************
*
* File: ServerApp.cpp
* Author: Ewan Begg
* Description: Example program that runs the FTP server.
*
* Usage: ftp_server_app <root-directory> [port]
*   e.g. ftp_server_app /tmp/device-files 2121
*
***************************************************************************/

#include <cstdint>
#include <exception>
#include <iostream>
#include <string>

#include <boost/asio/io_context.hpp>

#include "Server.hpp"

/**
* @brief Start a server on all interfaces and serve clients until killed.
*
* @param argumentCount Number of command-line arguments.
* @param arguments The arguments: root directory, then an optional port.
* @return 0 on clean exit, 1 on a usage or start-up error.
*/
int main(int argumentCount, char* arguments[])
{
    int exitCode = 0;

    if (argumentCount < 2)
    {
        std::cerr << "Usage: " << arguments[0] << " <root-directory> [port]\n";
        exitCode = 1;
    }
    else
    {
        try
        {
            const std::uint16_t port = (argumentCount > 2)
                ? static_cast<std::uint16_t>(std::stoul(arguments[2]))
                : static_cast<std::uint16_t>(2121);

            boost::asio::io_context ioContext;
            FTP_Server::Server server(ioContext, "0.0.0.0", port, arguments[1]);
            std::cout << "Serving " << arguments[1] << " on port " << server.port() << "\n";
            server.run();
        }
        catch (const std::exception& startupError)
        {
            std::cerr << "Server failed to start: " << startupError.what() << "\n";
            exitCode = 1;
        }
    }

    return exitCode;
}
