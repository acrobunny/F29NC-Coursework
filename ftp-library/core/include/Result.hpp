/*****************************************************************************
 *
 * File: Result.hpp
 * Author: Ewan Begg
 * Description: Exception-free error handling: Error, ErrorCode and Result<T>.
 *
 * A Result<T> holds either a value of type T or an Error. It is the return
 * type for any core operation that can fail at runtime (socket I/O, protocol
 * violations). Header-only, C++17, no exceptions and no heap use of its own.
 *
 * @code
 * FTP_Core::Result<std::size_t> r = sock.recv(buf, sizeof buf);
 * if (!r) {
 *     log(r.error().message);
 *     return r.error();
 * }
 * use(r.value());
 * @endcode
 *
 ****************************************************************************/
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>

namespace FTP_Core 
{

    /**
    * @brief Categories of failure that core operations can report.
    */
    enum class ErrorCode 
    {
        SocketError,      /** The underlying socket call failed. */
        ConnectionClosed, /** The peer closed the connection unexpectedly. */
        LineTooLong,      /** A control line exceeded the maximum length. */
        Malformed,        /** Received data did not follow the FTP protocol. */
        RemoteError,      /** The peer replied with an error or unexpected code. */
        FileError,        /** A local file could not be opened, read or written. */
        ChecksumMismatch, /** The transferred file's CRC32 did not match the source. */
    };

    /**
    * @brief Get a fixed name for an ErrorCode, for logging.
    *
    * @param code The error code.
    * @return The enumerator name.
    */
    constexpr std::string_view toString(ErrorCode code) noexcept
    {
        switch (code) {
        case ErrorCode::SocketError:      return "SocketError";
        case ErrorCode::ConnectionClosed: return "ConnectionClosed";
        case ErrorCode::LineTooLong:      return "LineTooLong";
        case ErrorCode::Malformed:        return "Malformed";
        case ErrorCode::RemoteError:      return "RemoteError";
        case ErrorCode::FileError:        return "FileError";
        case ErrorCode::ChecksumMismatch: return "ChecksumMismatch";
        }
        return "Unknown";
    }

    /**
    * @brief Describes why an operation failed.
    */
    struct Error {
        /** @brief The category of failure */
        ErrorCode code;

        /** @brief Human-readable detail. */
        std::string message;
    };

    /**
    * @brief Either a value of type T or an Error.
    *
    * Constructs implicitly from either, so functions can simply
    * `return value;` or `return Error{ErrorCode::Malformed, "bad code"};`.
    *
    * @tparam T The success type. Must not be Error, a reference or void
    *           (see Result<void>).
    */
    template <typename T>
    class Result 
    {
        static_assert(!std::is_same_v<std::decay_t<T>, Error>, "Result<Error> is ambiguous");
        static_assert(!std::is_reference_v<T>, "Result<T&> is not supported");

    private:
        /** @brief Index 0 holds the value, index 1 the error. */
        std::variant<T, Error> data;

    public:
        /**
        * @brief Construct a successful Result.
        *
        * @param value The value to hold.
        */
        Result(T value) : data(std::in_place_index<0>, std::move(value)) {}

        /**
        * @brief Construct a failed Result.
        *
        * @param error The error to hold.
        */
        Result(Error error) : data(std::in_place_index<1>, std::move(error)) {}

        /**
        * @brief Check whether the Result holds a value.
        *
        * @return True on success, false on error.
        */
        [[nodiscard]] bool ok() const noexcept { return data.index() == 0; }

        /**
        * @brief Same as ok(), so a Result can be used in `if (result)`.
        */
        explicit operator bool() const noexcept { return ok(); }

        /**
        * @brief Access the value. Throws std::bad_variant_access if the Result holds an error.
        *
        * @return Reference to the held value.
        */
        [[nodiscard]] T& value() &
        {
            return std::get<0>(data);
        }

        /** @copydoc value() & */
        [[nodiscard]] const T& value() const&
        {
            return std::get<0>(data);
        }

        /**
        * @brief Move the value out of a temporary Result. Throws std::bad_variant_access on error.
        *
        * @return The held value, moved.
        */
        [[nodiscard]] T&& value() &&
        {
            return std::get<0>(std::move(data));
        }

        /**
        * @brief Get the value, or a fallback if the Result holds an error.
        *
        * @param fallback Value to return when the Result holds an error;
        *                 converted to T.
        */
        template <typename U>
        [[nodiscard]] T valueOr(U&& fallback) const&
        {
            return ok() ? std::get<0>(data) : static_cast<T>(std::forward<U>(fallback));
        }

        /**
        * @brief Access the error. Throws std::bad_variant_access if the Result holds a value.
        *
        * @return Reference to the held error.
        */
        [[nodiscard]] const Error& error() const&
        {
            return std::get<1>(data);
        }
    };

    /**
    * @brief Result for operations that return nothing on success.
    *
    * Default-constructed means success, so functions can `return {};`.
    */
    template <>
    class Result<void> 
    {
    private:
        /** @brief Empty on success. */
        std::optional<Error> resultError;

    public:
        /** @brief Construct a successful Result. */
        Result() = default;

        /**
        * @brief Construct a failed Result.
        *
        * @param error The error to hold.
        */
        Result(Error error) : resultError(std::move(error)) {}

        /**
        * @brief Check whether the operation succeeded.
        *
        * @return True on success, false on error.
        */
        [[nodiscard]] bool ok() const noexcept { return !resultError.has_value(); }

        /**
        * @brief Same as ok(), so a Result can be used in `if (result)`.
        */
        explicit operator bool() const noexcept { return ok(); }

        /**
        * @brief Access the error. Throws std::bad_optional_access if the operation succeeded.
        *
        * @return Reference to the held error.
        */
        [[nodiscard]] const Error& error() const&
        {
            return resultError.value();
        }
    };

} // namespace FTP_Core