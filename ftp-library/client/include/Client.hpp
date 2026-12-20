/***************************************************************************
*
* File: Client.hpp
* Author: Ewan Begg
* Description: The FTP client the application uses to deploy files to, and
*              retrieve files from, one server.
*
***************************************************************************/

#ifndef FTP_CLIENT_CLIENT_HPP
#define FTP_CLIENT_CLIENT_HPP

#include <atomic>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>

#include <boost/asio/io_context.hpp>

#include "ClientSettings.hpp"
#include "Result.hpp"

namespace FTP::Client
{
    struct TransferRequest;
    class Transfer;

    /**
    * @ingroup ClientApi
    * @brief Makes deploy and retrieve requests to one server, without
    *        blocking the caller.
    *
    * Each call returns straight away. The request runs on the client's
    * worker thread, and its result arrives through the CompletionCallback.
    * One request runs at a time; a request made while another is running
    * is refused with Busy. A request counts as finished just before its
    * callback runs, so the next request can be started from inside the
    * callback, or as soon as the callback has signalled another thread.
    *
    * If a request ends Interrupted, the application decides whether and
    * when to call the matching resume function.
    *
    * @code
    * Client client(settings);
    *
    * client.deploy("/local/file.bin", "file.bin",
    *     [](const TransferResult& result)
    *     {
    *         // Succeeded, Interrupted (resume later) or Failed
    *     });
    * @endcode
    */
    class Client
    {
    private:
        /** @brief Server and time limits given at construction. */
        ClientSettings settings;

        /** @brief Runs the client's sockets. */
        boost::asio::io_context ioContext;

        /** @brief Runs the current request. */
        std::thread worker;

        /** @brief Guards worker: a request can be started from a callback, on the worker itself. */
        std::mutex workerLock;

        /** @brief True while a request is running. */
        std::atomic<bool> busy{false};

        /** @brief Set by the destructor, so a stopped request's callback is not called. */
        std::atomic<bool> stopping{false};

        /** @brief The request being run; only used on the worker thread. */
        Transfer* activeTransfer = nullptr;

        /**
        * @brief Start a request on a new worker thread, unless one is running.
        *
        * @param request What to transfer.
        * @param onComplete Called once with the result.
        * @param onProgress Optional; called after each chunk.
        * @return Success if the request was started, or Busy.
        */
        Core::Result<void> startRequest(TransferRequest request, CompletionCallback onComplete,
                                        TransferProgress onProgress);

    public:
        /**
        * @brief Create a client for one server. Nothing is opened until a request.
        *
        * @param settingsIn Server address, port and time limits.
        * @throws std::invalid_argument if the host is empty.
        */
        explicit Client(ClientSettings settingsIn);

        /**
        * @brief Stop any request in progress and wait for the worker thread.
        *
        * The stopped request's callback is not called.
        */
        ~Client();

        Client(const Client&) = delete;
        Client& operator=(const Client&) = delete;

        /**
        * @brief Send a local file to the server, replacing any copy there.
        *
        * @param localPath The file to send.
        * @param remoteName The name to store it under.
        * @param onComplete Called once with the result.
        * @param onProgress Optional; called after each chunk.
        * @return Success if the request was started, or Busy.
        */
        Core::Result<void> deploy(const std::filesystem::path& localPath, const std::string& remoteName,
                                  CompletionCallback onComplete, TransferProgress onProgress = {});

        /**
        * @brief Finish an interrupted deploy, sending only the part the server lacks.
        *
        * @param localPath The file to send.
        * @param remoteName The name it is stored under.
        * @param onComplete Called once with the result.
        * @param onProgress Optional; called after each chunk.
        * @return Success if the request was started, or Busy.
        */
        Core::Result<void> resumeDeploy(const std::filesystem::path& localPath, const std::string& remoteName,
                                        CompletionCallback onComplete, TransferProgress onProgress = {});

        /**
        * @brief Fetch a file from the server, replacing any local copy.
        *
        * @param remoteName The file on the server.
        * @param localPath Where to save it.
        * @param onComplete Called once with the result.
        * @param onProgress Optional; called after each chunk.
        * @return Success if the request was started, or Busy.
        */
        Core::Result<void> retrieve(const std::string& remoteName, const std::filesystem::path& localPath,
                                    CompletionCallback onComplete, TransferProgress onProgress = {});

        /**
        * @brief Finish an interrupted retrieve, fetching only the part still missing.
        *
        * @param remoteName The file on the server.
        * @param localPath The partly retrieved local file.
        * @param onComplete Called once with the result.
        * @param onProgress Optional; called after each chunk.
        * @return Success if the request was started, or Busy.
        */
        Core::Result<void> resumeRetrieve(const std::string& remoteName, const std::filesystem::path& localPath,
                                          CompletionCallback onComplete, TransferProgress onProgress = {});

        /**
        * @brief Whether a request is running.
        *
        * @return True from a successful request call until the request
        *         finishes, just before its callback runs.
        */
        bool isBusy() const;
    };
} // namespace FTP::Client

#endif // FTP_CLIENT_CLIENT_HPP