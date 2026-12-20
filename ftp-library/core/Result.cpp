/***************************************************************************
*
* File: Result.cpp
* Author: Ewan Begg
* Description: Error classification, error names, and Result<void>.
*
***************************************************************************/

#include <utility>

#include "Result.hpp"

namespace FTP::Core
{
    bool isResumable(ErrorCode code)
    {
        /* Only failures caused by the connection itself can be fixed by trying again
           from where the transfer stopped */
        return code == ErrorCode::ConnectionClosed
            || code == ErrorCode::TimedOut
            || code == ErrorCode::SocketError;
    }

    std::string_view toString(ErrorCode code)
    {
        std::string_view name = "Unknown";

        switch (code)
        {
            case ErrorCode::ConnectionClosed: name = "ConnectionClosed"; break;
            case ErrorCode::TimedOut:         name = "TimedOut";         break;
            case ErrorCode::SocketError:      name = "SocketError";      break;
            case ErrorCode::LineTooLong:      name = "LineTooLong";      break;
            case ErrorCode::Malformed:        name = "Malformed";        break;
            case ErrorCode::RemoteError:      name = "RemoteError";      break;
            case ErrorCode::FileError:        name = "FileError";        break;
            case ErrorCode::ChecksumMismatch: name = "ChecksumMismatch"; break;
            case ErrorCode::Busy:             name = "Busy";             break;
        }

        return name;
    }

    Result<void>::Result() = default;

    Result<void>::Result(Error error)
        : failure(std::move(error))
    {
    }

    bool Result<void>::ok() const noexcept
    {
        return !failure.has_value();
    }

    Result<void>::operator bool() const noexcept
    {
        return ok();
    }

    const Error& Result<void>::error() const&
    {
        /* value() throws std::bad_optional_access when the operation succeeded, which
           is the documented behaviour, so the access is deliberately unchecked */
        return failure.value(); /* NOLINT(bugprone-unchecked-optional-access) */
    }
} // namespace FTP::Core