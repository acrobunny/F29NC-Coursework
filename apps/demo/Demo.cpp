/***************************************************************************
*
* File: Demo.cpp
* Author: Ewan Begg
* Description: The laptop side of the demonstration: uploads a file to the
*              server, downloads it back, and checks the two are the same.
*              An interrupted transfer can be resumed by pressing Enter.
*
***************************************************************************/

#include <chrono>
#include <cstdint>
#include <exception>
#include <functional>
#include <future>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>

#include "Checksum.hpp"
#include "Client.hpp"
#include "CommandLine.hpp"

namespace
{
    using FTP::Client::CompletionCallback;
    using FTP::Client::Outcome;
    using FTP::Client::TransferProgress;
    using FTP::Client::TransferResult;

    constexpr const char* USAGE =
        "Usage: ftp-demo --host <address> --file <path> [--port <port>] [--name <remote name>]\n"
        "\n"
        "  --host  The server, e.g. the Raspberry Pi's address\n"
        "  --file  File to upload, then download back as <file>.downloaded\n"
        "  --port  Server port (default 2121)\n"
        "  --name  Name to store it under on the server (default: the file's name)\n";

    /* Starts one request, given its two callbacks */
    using StartRequest = std::function<FTP::Core::Result<void>(CompletionCallback, TransferProgress)>;

    /* "1.5 MiB", "300 KiB", "12 B" */
    std::string readableSize(std::uint64_t bytes)
    {
        std::ostringstream text;
        text << std::fixed << std::setprecision(1);
        if (bytes >= std::uint64_t{1024} * 1024)
        {
            text << static_cast<double>(bytes) / (1024.0 * 1024.0) << " MiB";
        }
        else if (bytes >= 1024)
        {
            text << static_cast<double>(bytes) / 1024.0 << " KiB";
        }
        else
        {
            text << bytes << " B";
        }
        return text.str();
    }

    /* A one-line progress bar, redrawn only when the percentage changes */
    class ProgressBar
    {
    private:
        std::mutex lock;
        int shownPercent = -1;

    public:
        void update(std::uint64_t bytesSoFar, std::uint64_t totalBytes)
        {
            const std::lock_guard<std::mutex> guard(lock);
            const int percent = totalBytes == 0 ? 100 : static_cast<int>(bytesSoFar * 100 / totalBytes);

            if (percent != shownPercent)
            {
                shownPercent = percent;
                const int filled = percent / 4;
                std::cout << "\r    [" << std::string(static_cast<std::size_t>(filled), '#')
                          << std::string(static_cast<std::size_t>(25 - filled), ' ') << "] " << std::setw(3) << percent
                          << "%  " << readableSize(bytesSoFar) << "\033[K" << std::flush;
            }
        }

        void finish()
        {
            const std::lock_guard<std::mutex> guard(lock);
            if (shownPercent >= 0)
            {
                std::cout << "\n";
            }
        }
    };

    /* Start a request and wait for its result, drawing progress meanwhile */
    TransferResult runAndWait(const StartRequest& start)
    {
        std::promise<TransferResult> finished;
        std::future<TransferResult> result = finished.get_future();
        ProgressBar progressBar;

        const FTP::Core::Result<void> started = start(
        [&finished](const TransferResult& transferResult)
        {
            finished.set_value(transferResult);
        },
        [&progressBar](std::uint64_t bytesSoFar, std::uint64_t totalBytes)
        {
            progressBar.update(bytesSoFar, totalBytes);
        });

        const TransferResult outcome = started.ok() ? result.get()
                                                    : TransferResult{Outcome::Failed, started.error(), 0};
        progressBar.finish();
        return outcome;
    }

    /*
     * Run a transfer. While it ends Interrupted, offer to resume it: the user
     * presses Enter (after, say, plugging the cable back in) or Ctrl+D to stop.
     */
    TransferResult transferWithResume(const StartRequest& first, const StartRequest& resume)
    {
        const auto started = std::chrono::steady_clock::now();
        TransferResult result = runAndWait(first);
        bool keepTrying = true;

        while (keepTrying && result.outcome == Outcome::Interrupted)
        {
            const std::string reason = result.error.has_value() ? result.error->message : "unknown";
            std::cout << "    Interrupted: " << reason << "\n"
                      << "    " << readableSize(result.bytesTransferred) << " sent before the interruption;"
                      << " resuming carries on from what the other side has.\n"
                      << "    Press Enter to resume, or Ctrl+D to give up... " << std::flush;

            std::string line;
            keepTrying = static_cast<bool>(std::getline(std::cin, line));
            if (keepTrying)
            {
                std::cout << "    Resuming.\n";
                result = runAndWait(resume);
            }
        }

        const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - started;
        if (result.outcome == Outcome::Succeeded)
        {
            std::cout << "    Done in " << std::fixed << std::setprecision(2) << elapsed.count() << " s\n";
        }
        else if (result.error.has_value())
        {
            std::cout << "\n    Failed: " << result.error->message << "\n";
        }
        return result;
    }

    /* Whether two files have the same CRC32 (and so, in practice, the same contents) */
    bool sameContents(const std::filesystem::path& first, const std::filesystem::path& second)
    {
        const FTP::Core::Result<std::uint32_t> firstChecksum = FTP::Core::fileCrc32(first);
        const FTP::Core::Result<std::uint32_t> secondChecksum = FTP::Core::fileCrc32(second);
        const bool same = firstChecksum.ok() && secondChecksum.ok() && firstChecksum.value() == secondChecksum.value();

        if (firstChecksum.ok() && secondChecksum.ok())
        {
            std::cout << "    Original:   CRC32 " << FTP::Core::checksumToHex(firstChecksum.value()) << "\n"
                      << "    Downloaded: CRC32 " << FTP::Core::checksumToHex(secondChecksum.value()) << "\n";
        }
        return same;
    }
} // namespace

int main(int argumentCount, char* arguments[])
{
    int exitCode = 1;

    try
    {
        const FTP::Apps::CommandLine commandLine(argumentCount, arguments);

        if (commandLine.wantsHelp() || !commandLine.has("--host") || !commandLine.has("--file"))
        {
            std::cout << USAGE;
            exitCode = commandLine.wantsHelp() ? 0 : 1;
        }
        else
        {
            const std::filesystem::path localFile = commandLine.text("--file");
            const std::string remoteName = commandLine.text("--name", localFile.filename().string());
            const std::filesystem::path downloadedFile = localFile.string() + ".downloaded";

            FTP::Client::ClientSettings settings;
            settings.host = commandLine.text("--host");
            settings.port = commandLine.port("--port", 2121);
            FTP::Client::Client client(settings);

            std::cout << "Server " << settings.host << ":" << settings.port << "\n\n"
                      << "Step 1/3: Upload " << localFile.string() << " as \"" << remoteName << "\" ("
                      << readableSize(std::filesystem::file_size(localFile)) << ")\n";

            const TransferResult uploaded = transferWithResume(
            [&](CompletionCallback onComplete, TransferProgress onProgress)
            {
                return client.deploy(localFile, remoteName, std::move(onComplete), std::move(onProgress));
            },
            [&](CompletionCallback onComplete, TransferProgress onProgress)
            {
                return client.resumeDeploy(localFile, remoteName, std::move(onComplete), std::move(onProgress));
            });

            if (uploaded.outcome == Outcome::Succeeded)
            {
                std::cout << "\nStep 2/3: Download \"" << remoteName << "\" to " << downloadedFile.string() << "\n";

                const TransferResult downloaded = transferWithResume(
                [&](CompletionCallback onComplete, TransferProgress onProgress)
                {
                    return client.retrieve(remoteName, downloadedFile, std::move(onComplete), std::move(onProgress));
                },
                [&](CompletionCallback onComplete, TransferProgress onProgress)
                {
                    return client.resumeRetrieve(remoteName, downloadedFile, std::move(onComplete), std::move(onProgress));
                });

                if (downloaded.outcome == Outcome::Succeeded)
                {
                    std::cout << "\nStep 3/3: Compare\n";
                    const bool same = sameContents(localFile, downloadedFile);
                    std::cout << (same ? "    The files match.\n" : "    The files are DIFFERENT.\n");
                    exitCode = same ? 0 : 1;
                }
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