/***************************************************************************
*
* File: Timeouts.hpp
* Author: Ewan Begg
* Description: Time limits applied to every connection.
*
***************************************************************************/

#ifndef FTP_CORE_TIMEOUTS_HPP
#define FTP_CORE_TIMEOUTS_HPP

#include <chrono>

namespace FTP::Core
{
    /**
    * @ingroup CoreErrorsAndSettings
    * @brief How long each kind of network wait may take before giving up.
    *
    * There is deliberately no limit on a whole transfer: a large file may
    * legitimately take minutes. Instead, a transfer fails only when no data
    * moves for @ref inactivity. Every timeout is reported as
    * ErrorCode::TimedOut, which is resumable.
    */
    struct Timeouts
    {
        /** @brief Longest wait for a TCP connection to be accepted. */
        std::chrono::milliseconds connect{5000};

        /** @brief Longest wait for a complete control line (a command or reply). */
        std::chrono::milliseconds reply{10000};

        /** @brief Longest time a data connection may go without moving any bytes. */
        std::chrono::milliseconds inactivity{30000};
    };
} // namespace FTP::Core

#endif // FTP_CORE_TIMEOUTS_HPP
