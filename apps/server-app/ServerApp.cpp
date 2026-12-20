/***************************************************************************
*
* File: ServerApp.cpp
* Author: Ewan Begg
* Description: The device side of the demonstration: an FTP server that
*              serves one folder and prints each completed session.
*
***************************************************************************/

#include <csignal>
#include <ctime>
#include <exception>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <optional>

#include <boost/asio/io_context.hpp>
#include <boost/asio/signal_set.hpp>

#include "CommandLine.hpp"
#include "RawReceiver.hpp"
#include "Server.hpp"

namespace
{
    constexpr const char* USAGE =
        "Usage: ftp-server-app --root <folder> [--address <ip>] [--port <port>] [--raw-port <port>]\n"
        "\n"
        "  --root      Folder to store and serve files in (must exist)\n"
        "  --address   Address to listen on (default 0.0.0.0, every interface)\n"
        "  --port      FTP port (default 2121)\n"
        "  --raw-port  Also accept plain TCP transfers on this port, for the\n"
        "              performance baseline (written to <root>/raw.bin)\n";

    /* Reports arrive on the server's thread; keep their lines from interleaving with others */
    std::mutex outputLock;

    void printReport(const FTP::Server::SessionReport& report)
    {
        const std::lock_guard<std::mutex> guard(outputLock);
        const std::time_t now = std::time(nullptr);

        std::cout << std::put_time(std::localtime(&now), "%H:%M:%S") << "  Session from "
                  << report.clientAddress.to_string() << " complete: ";

        if (report.deployedFiles.empty())
        {
            std::cout << "no files deployed\n";
        }
        else
        {
            std::cout << report.deployedFiles.size() << " file(s) deployed\n";
            for (const std::string& fileName : report.deployedFiles)
            {
                std::cout << "            " << fileName << "\n";
            }
        }
        std::cout << std::flush;
    }

    /* Block until Ctrl+C (SIGINT) or SIGTERM */
    void waitForShutdownSignal()
    {
        boost::asio::io_context signalContext;
        boost::asio::signal_set signals(signalContext, SIGINT, SIGTERM);
        signals.async_wait([](const boost::system::error_code& /*errorCode*/, int /*signalNumber*/)
        {
        });
        signalContext.run();
    }
} // namespace

int main(int argumentCount, char* arguments[])
{
    int exitCode = 0;

    try
    {
        const FTP::Apps::CommandLine commandLine(argumentCount, arguments);

        if (commandLine.wantsHelp() || !commandLine.has("--root"))
        {
            std::cout << USAGE;
            exitCode = commandLine.wantsHelp() ? 0 : 1;
        }
        else
        {
            FTP::Server::ServerSettings settings;
            settings.address = commandLine.text("--address", "0.0.0.0");
            settings.port = commandLine.port("--port", 2121);
            settings.rootDirectory = commandLine.text("--root");

            FTP::Server::Server server(settings, printReport);
            const FTP::Core::Result<void> started = server.start();

            if (!started.ok())
            {
                std::cerr << "Could not start: " << started.error().message << "\n";
                exitCode = 1;
            }
            else
            {
                std::cout << "Serving " << settings.rootDirectory.string() << " on " << settings.address << ":"
                          << server.port() << "\n";

                std::optional<FTP::Apps::RawReceiver> rawReceiver;
                if (commandLine.has("--raw-port"))
                {
                    const std::uint16_t rawPort = commandLine.port("--raw-port", 0);
                    rawReceiver.emplace(settings.rootDirectory / "raw.bin", settings.address, rawPort);
                    std::cout << "Raw TCP baseline on " << settings.address << ":" << rawPort << "\n";
                }

                std::cout << "Press Ctrl+C to stop.\n" << std::flush;
                waitForShutdownSignal();

                std::cout << "\nStopping.\n";
                rawReceiver.reset();
                server.stop();
            }
        }
    }
    catch (const std::exception& error)
    {
        std::cerr << "Error: " << error.what() << "\n";
        exitCode = 1;
    }

    return exitCode;
}