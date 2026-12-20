/***************************************************************************
*
* File: Client.cpp
* Author: Ewan Begg
* Description: The FTP client the application uses to deploy files to, and
*              retrieve files from, one server.
*
***************************************************************************/

#include "Client.hpp"

#include <stdexcept>
#include <utility>

#include <boost/asio/post.hpp>

#include "Transfer.hpp"

namespace FTP::Client
{
    Client::Client(ClientSettings settingsIn)
        : settings(std::move(settingsIn))
    {
        if (settings.host.empty())
        {
            throw std::invalid_argument("Client: the server host is empty");
        }
    }

    Client::~Client()
    {
        /* Refuse new requests, including any a callback tries to start from now on */
        stopping = true;

        /* A destructor must not throw; only the mutex or join() could, and
           neither failure can be recovered here */
        try
        {
            std::thread finishing;
            {
                const std::lock_guard<std::mutex> guard(workerLock);
                finishing = std::move(worker);
            }

            if (finishing.joinable())
            {
                /*
                 * The worker owns the sockets, so the shutdown is posted to run
                 * on the worker thread: close the request's control connection,
                 * and stop the io_context so a data transfer in progress is
                 * interrupted too.
                 */
                boost::asio::post(ioContext, [this]()
                {
                    if (activeTransfer != nullptr)
                    {
                        activeTransfer->stop();
                    }
                    ioContext.stop();
                });

                /* Destroyed from its own callback: that thread cannot join itself */
                if (finishing.get_id() == std::this_thread::get_id())
                {
                    finishing.detach();
                }
                else
                {
                    finishing.join();
                }
            }
        }
        catch (...) // NOLINT(bugprone-empty-catch): nothing useful to do while destroying
        {
        }
    }

    Core::Result<void> Client::deploy(const std::filesystem::path& localPath, const std::string& remoteName,
                                      CompletionCallback onComplete, TransferProgress onProgress)
    {
        return startRequest(TransferRequest{TransferRequest::Direction::Deploy, localPath, remoteName, false},
                            std::move(onComplete), std::move(onProgress));
    }

    Core::Result<void> Client::resumeDeploy(const std::filesystem::path& localPath, const std::string& remoteName,
                                            CompletionCallback onComplete, TransferProgress onProgress)
    {
        return startRequest(TransferRequest{TransferRequest::Direction::Deploy, localPath, remoteName, true},
                            std::move(onComplete), std::move(onProgress));
    }

    Core::Result<void> Client::retrieve(const std::string& remoteName, const std::filesystem::path& localPath,
                                        CompletionCallback onComplete, TransferProgress onProgress)
    {
        return startRequest(TransferRequest{TransferRequest::Direction::Retrieve, localPath, remoteName, false},
                            std::move(onComplete), std::move(onProgress));
    }

    Core::Result<void> Client::resumeRetrieve(const std::string& remoteName, const std::filesystem::path& localPath,
                                              CompletionCallback onComplete, TransferProgress onProgress)
    {
        return startRequest(TransferRequest{TransferRequest::Direction::Retrieve, localPath, remoteName, true},
                            std::move(onComplete), std::move(onProgress));
    }

    bool Client::isBusy() const
    {
        return busy;
    }

    Core::Result<void> Client::startRequest(TransferRequest request, CompletionCallback onComplete,
                                            TransferProgress onProgress)
    {
        Core::Result<void> outcome;

        /* Claim the client in one step, so two callers cannot both start a request */
        bool wasBusy = false;
        if (!busy.compare_exchange_strong(wasBusy, true))
        {
            outcome = Core::Error{Core::ErrorCode::Busy, "A request is already running"};
        }
        else
        {
            /* The worker can start a request from its own callback while this
               thread is still storing it, so every use of worker is locked */
            const std::lock_guard<std::mutex> guard(workerLock);

            if (stopping)
            {
                busy = false;
                outcome = Core::Error{Core::ErrorCode::Busy, "The client is being destroyed"};
            }
            else
            {
                /* The previous request has finished (busy was false); its thread is
                   at most finishing its callback. If this call comes from inside that
                   callback, it is that thread, which cannot join itself: let it
                   finish on its own instead. */
                if (worker.joinable() && worker.get_id() == std::this_thread::get_id())
                {
                    worker.detach();
                }
                else if (worker.joinable())
                {
                    worker.join();
                }

                worker = std::thread(
                [this, request = std::move(request), onComplete = std::move(onComplete), onProgress = std::move(onProgress)]()
                {
                    Transfer transfer(ioContext, settings, request);

                    activeTransfer = &transfer;
                    const TransferResult result = transfer.run(onProgress);
                    activeTransfer = nullptr;

                    /* Finished before the callback runs, so the callback (or whoever
                       it wakes) can start the next request straight away. The
                       destructor sets stopping first, so a stopped request stays
                       unreported. */
                    const bool report = !stopping && onComplete;
                    busy = false;

                    if (report)
                    {
                        onComplete(result);
                    }
                });
            }
        }

        return outcome;
    }
} // namespace FTP::Client