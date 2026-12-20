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
        stopping = true;

        /* A destructor must not throw. Nothing here can, except join() if the
           client is destroyed from its own callback, which cannot be recovered */
        try
        {
            if (worker.joinable())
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

                worker.join();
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
            /* The previous request's thread has already run its callback (busy was
               false), so this only waits for it to exit */
            if (worker.joinable())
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

                /* A request stopped by the destructor is not reported */
                if (!stopping && onComplete)
                {
                    onComplete(result);
                }

                busy = false;
            });
        }

        return outcome;
    }
} // namespace FTP::Client