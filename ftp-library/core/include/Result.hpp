/***************************************************************************
*
* File: Result.hpp
* Author: Ewan Begg
* Description: Result and error types returned by every runtime operation.
*
***************************************************************************/

#ifndef FTP_CORE_RESULT_HPP
#define FTP_CORE_RESULT_HPP

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace FTP::Core
{
    /**
    * @ingroup CoreErrorsAndSettings
    * @brief Why an operation failed.
    *
    * Codes are split into two kinds, which decide what the application can
    * do next (see isResumable()):
    * - **Interrupted**: the transfer stopped part-way and can be resumed.
    * - **Failed**: retrying the same request will not help.
    */
    enum class ErrorCode
    {
        ConnectionClosed, /**< Interrupted: the peer closed the connection part-way. */
        TimedOut,         /**< Interrupted: a connect, reply or inactivity timeout expired. */
        SocketError,      /**< Interrupted: the operating system reported a network error. */
        LineTooLong,      /**< Failed: a control line exceeded the maximum length. */
        Malformed,        /**< Failed: received data did not follow the protocol. */
        RemoteError,      /**< Failed: the peer replied with an error code. */
        FileError,        /**< Failed: a local file could not be opened, read or written. */
        ChecksumMismatch, /**< Failed: the transferred file's CRC32 did not match the source. */
        Busy,             /**< Failed: a request was made while another was still running. */
    };

    /**
    * @ingroup CoreErrorsAndSettings
    * @brief Check whether a failure can be fixed by resuming the transfer.
    *
    * @param code The error code.
    * @return True for ConnectionClosed, TimedOut and SocketError.
    */
    bool isResumable(ErrorCode code);

    /**
    * @ingroup CoreErrorsAndSettings
    * @brief Get the name of an ErrorCode, for logging.
    *
    * @param code The error code.
    * @return The enumerator's name, e.g. "TimedOut".
    */
    std::string_view toString(ErrorCode code);

    /**
    * @ingroup CoreErrorsAndSettings
    * @brief Describes why an operation failed.
    */
    struct Error
    {
        /** @brief The kind of failure, for program logic. */
        ErrorCode code;

        /** @brief Human-readable detail, for logs. May be empty. */
        std::string message;
    };

    /**
    * @ingroup CoreErrorsAndSettings
    * @brief Either a value of type T or an Error.
    *
    * Returned by operations that can fail at runtime (network, files,
    * protocol). Invalid construction of an object is reported by throwing
    * instead, as it is a programming error rather than a runtime failure.
    *
    * Constructs implicitly from either a T or an Error, so functions can
    * `return value;` or `return Error{...};`.
    *
    * @tparam T The success type. Must not be Error, a reference or void
    *           (see Result<void>).
    */
    template <typename T>
    class Result
    {
    private:
        /** @brief Index 0 holds the value, index 1 the error. */
        std::variant<T, Error> data;

    public:
        /**
        * @brief Construct a successful Result.
        *
        * @param value The value to hold.
        */
        Result(T value);

        /**
        * @brief Construct a failed Result.
        *
        * @param error The error to hold.
        */
        Result(Error error);

        /**
        * @brief Check whether the Result holds a value.
        *
        * @return True on success, false on error.
        */
        [[nodiscard]] bool ok() const noexcept;

        /**
        * @brief Same as ok(), so a Result can be used in `if (result)`.
        */
        explicit operator bool() const noexcept;

        /**
        * @brief Access the value.
        *
        * @return Reference to the held value.
        * @throws std::bad_variant_access if the Result holds an error.
        */
        [[nodiscard]] const T& value() const&;

        /**
        * @brief Move the value out of a temporary Result.
        *
        * @return The held value.
        * @throws std::bad_variant_access if the Result holds an error.
        */
        [[nodiscard]] T&& value() &&;

        /**
        * @brief Access the error.
        *
        * @return Reference to the held error.
        * @throws std::bad_variant_access if the Result holds a value.
        */
        [[nodiscard]] const Error& error() const&;
    };

    /**
    * @ingroup CoreErrorsAndSettings
    * @brief Result for operations that return nothing on success.
    *
    * Default-constructed means success, so functions can `return {};`.
    */
    template <>
    class Result<void>
    {
    private:
        /** @brief Empty on success. */
        std::optional<Error> failure;

    public:
        /** @brief Construct a successful Result. */
        Result();

        /**
        * @brief Construct a failed Result.
        *
        * @param error The error to hold.
        */
        Result(Error error);

        /**
        * @brief Check whether the operation succeeded.
        *
        * @return True on success, false on error.
        */
        [[nodiscard]] bool ok() const noexcept;

        /**
        * @brief Same as ok(), so a Result can be used in `if (result)`.
        */
        explicit operator bool() const noexcept;

        /**
        * @brief Access the error.
        *
        * @return Reference to the held error.
        * @throws std::bad_optional_access if the operation succeeded.
        */
        [[nodiscard]] const Error& error() const&;
    };

    /* Result<T> is a template, so its member definitions must be in the header */

    template <typename T>
    Result<T>::Result(T value)
        : data(std::in_place_index<0>, std::move(value))
    {
    }

    template <typename T>
    Result<T>::Result(Error error)
        : data(std::in_place_index<1>, std::move(error))
    {
    }

    template <typename T>
    bool Result<T>::ok() const noexcept
    {
        return data.index() == 0;
    }

    template <typename T>
    Result<T>::operator bool() const noexcept
    {
        return ok();
    }

    template <typename T>
    const T& Result<T>::value() const&
    {
        /* std::get throws std::bad_variant_access when the Result holds an error */
        return std::get<0>(data);
    }

    template <typename T>
    T&& Result<T>::value() &&
    {
        return std::get<0>(std::move(data));
    }

    template <typename T>
    const Error& Result<T>::error() const&
    {
        return std::get<1>(data);
    }
} // namespace FTP::Core

#endif // FTP_CORE_RESULT_HPP