/***************************************************************************
*
* File: RemoteSupport.hpp
* Author: Ewan Begg
* Description: Helpers for the remote tests: a client that waits for each
*              request, timing it, and test files.
*
***************************************************************************/

#ifndef FTP_REMOTE_SUPPORT_HPP
#define FTP_REMOTE_SUPPORT_HPP

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <future>
#include <iterator>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Client.hpp"
#include "RemoteOptions.hpp"

namespace RemoteTests
{
    using FTP::Client::Outcome;
    using FTP::Client::TransferResult;
    using Clock = std::chrono::steady_clock;

    /** @brief A request's result, and how long it took. */
    struct TimedResult
    {
        /** @brief What the completion callback reported. */
        TransferResult result;

        /** @brief From the request call to the completion callback. */
        double seconds = 0.0;

        /** @brief From the request call to the last progress callback (end of the data). */
        double dataSeconds = 0.0;

        /** @brief Every progress value, in order. */
        std::vector<std::uint64_t> progress;
    };

    /**
    * @brief Client settings for the server given on the command line.
    */
    inline FTP::Client::ClientSettings remoteSettings()
    {
        FTP::Client::ClientSettings settings;
        settings.host = remoteOptions().host;
        settings.port = remoteOptions().port;
        return settings;
    }

    /**
    * @brief A Client whose requests block until they finish, for tests.
    */
    class WaitingClient
    {
    private:
        FTP::Client::Client client;

        /* What one request reports, guarded because callbacks run on the client's thread */
        struct Recording
        {
            std::mutex lock;
            std::promise<TransferResult> finished;
            Clock::time_point lastProgress;
            std::vector<std::uint64_t> progress;
        };

        template <typename StartRequest>
        TimedResult runAndWait(StartRequest start)
        {
            Recording recording;
            const Clock::time_point started = Clock::now();
            recording.lastProgress = started;

            const FTP::Core::Result<void> accepted = start(
            [&recording](const TransferResult& result)
            {
                recording.finished.set_value(result);
            },
            [&recording](std::uint64_t bytesSoFar, std::uint64_t /*totalBytes*/)
            {
                const std::lock_guard<std::mutex> guard(recording.lock);
                recording.lastProgress = Clock::now();
                recording.progress.push_back(bytesSoFar);
            });

            TimedResult timed{TransferResult{Outcome::Failed, std::nullopt, 0}, 0.0, 0.0, {}};
            if (accepted.ok())
            {
                timed.result = recording.finished.get_future().get();
            }
            else
            {
                timed.result.error = accepted.error();
            }

            const std::lock_guard<std::mutex> guard(recording.lock);
            timed.seconds = std::chrono::duration<double>(Clock::now() - started).count();
            timed.dataSeconds = std::chrono::duration<double>(recording.lastProgress - started).count();
            timed.progress = recording.progress;
            return timed;
        }

    public:
        explicit WaitingClient(FTP::Client::ClientSettings settings = remoteSettings())
            : client(std::move(settings))
        {
        }

        TimedResult deploy(const std::filesystem::path& localPath, const std::string& remoteName, bool resume = false)
        {
            return runAndWait([&](FTP::Client::CompletionCallback onComplete, FTP::Client::TransferProgress onProgress)
            {
                return resume ? client.resumeDeploy(localPath, remoteName, std::move(onComplete), std::move(onProgress))
                              : client.deploy(localPath, remoteName, std::move(onComplete), std::move(onProgress));
            });
        }

        TimedResult retrieve(const std::string& remoteName, const std::filesystem::path& localPath, bool resume = false)
        {
            return runAndWait([&](FTP::Client::CompletionCallback onComplete, FTP::Client::TransferProgress onProgress)
            {
                return resume ? client.resumeRetrieve(remoteName, localPath, std::move(onComplete), std::move(onProgress))
                              : client.retrieve(remoteName, localPath, std::move(onComplete), std::move(onProgress));
            });
        }
    };

    /**
    * @brief A local scratch folder, deleted at the end.
    */
    struct ScratchFolder
    {
        std::filesystem::path path = std::filesystem::temp_directory_path()
                                     / ("ftp-remote-" + std::to_string(Clock::now().time_since_epoch().count()));

        ScratchFolder()
        {
            std::filesystem::create_directories(path);
        }

        ~ScratchFolder()
        {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    };

    /** @brief Predictable test data of the given size. */
    inline std::string makeContents(std::size_t size, char salt = 0)
    {
        std::string contents(size, '\0');
        for (std::size_t index = 0; index < size; ++index)
        {
            contents[index] = static_cast<char>((index * 31 + 7 + static_cast<std::size_t>(salt)) % 251);
        }
        return contents;
    }

    /** @brief Write bytes to a file, replacing it. */
    inline void writeFile(const std::filesystem::path& filePath, const std::string& contents)
    {
        std::ofstream(filePath, std::ios::binary) << contents;
    }

    /** @brief Read a whole file. */
    inline std::string readFile(const std::filesystem::path& filePath)
    {
        std::ifstream input(filePath, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), {});
    }
} // namespace RemoteTests

#endif // FTP_REMOTE_SUPPORT_HPP