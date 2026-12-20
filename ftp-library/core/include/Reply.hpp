/***************************************************************************
*
* File: Reply.hpp
* Author: Ewan Begg
* Description: An FTP reply, the reply codes the library uses, and
*              conversion to and from control lines.
*
***************************************************************************/

#ifndef FTP_CORE_REPLY_HPP
#define FTP_CORE_REPLY_HPP

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace FTP::Core
{
    /**
    * @ingroup CoreControlChannel
    * @brief The reply codes this library sends and expects (RFC 959 and 3659).
    *
    * The first digit gives the kind of reply: 1 = in progress, 2 = success,
    * 3 = more information needed, 4 = temporary failure, 5 = permanent failure.
    */
    namespace ReplyCode
    {
        constexpr std::uint16_t OpeningDataConnection    = 150; /**< About to transfer data. */
        constexpr std::uint16_t FileStatus               = 213; /**< Reply to SIZE, with the size. */
        constexpr std::uint16_t Ready                    = 220; /**< Greeting on connect. */
        constexpr std::uint16_t Goodbye                  = 221; /**< Reply to QUIT. */
        constexpr std::uint16_t TransferComplete         = 226; /**< Data connection closed after a transfer. */
        constexpr std::uint16_t EnteringPassiveMode      = 227; /**< Reply to PASV, with the data port. */
        constexpr std::uint16_t FileActionOk             = 250; /**< DELE done, or XCRC result. */
        constexpr std::uint16_t RestartPending           = 350; /**< REST accepted; applies to the next transfer. */
        constexpr std::uint16_t CannotOpenDataConnection = 425; /**< No data connection could be made. */
        constexpr std::uint16_t TransferAborted          = 451; /**< Transfer failed part-way. */
        constexpr std::uint16_t SyntaxError              = 500; /**< Line was not a valid command. */
        constexpr std::uint16_t BadArgument              = 501; /**< Argument not allowed, e.g. a path outside the root. */
        constexpr std::uint16_t NotImplemented           = 502; /**< Command not supported. */
        constexpr std::uint16_t FileUnavailable          = 550; /**< File not found or not accessible. */
    } // namespace ReplyCode

    /**
    * @ingroup CoreControlChannel
    * @brief One FTP reply, possibly spanning several lines.
    */
    struct Reply
    {
        /** @brief Three-digit reply code, 100 to 599 (see ReplyCode). */
        std::uint16_t code;

        /**
        * @brief Reply text lines, without the code or separators.
        *
        * Always holds at least one line. More than one means the reply is
        * sent in multi-line form.
        */
        std::vector<std::string> lines;
    };

    /**
    * @ingroup CoreControlChannel
    * @brief Format a Reply as control-line text (server side).
    *
    * Single line: `"220 Ready"`. Multi-line: the first line uses
    * `"<code>-"`, the last `"<code> "`, joined with CRLF. Middle lines that
    * start with a digit are prefixed with a space (RFC 959 4.2). No trailing
    * CRLF is added.
    *
    * @param reply The reply to format. Must hold at least one line.
    * @return The formatted text.
    */
    std::string formatReply(const Reply& reply);

    /**
    * @ingroup CoreControlChannel
    * @brief Assembles Replies from control lines one at a time (client side).
    *
    * A reply may span several lines, so the parser keeps the partly built
    * reply between calls.
    *
    * @code
    * ReplyParser parser;
    * parser.feed("211-Features:");  // std::nullopt
    * parser.feed(" SIZE");          // std::nullopt
    * parser.feed("211 End");        // Reply{211, {"Features:", " SIZE", "End"}}
    * @endcode
    */
    class ReplyParser
    {
    private:
        /** @brief The multi-line reply being assembled, if any. */
        std::optional<Reply> pending;

    public:
        /**
        * @brief Feed in one control line.
        *
        * @param line One line with its CRLF already removed.
        * @return The completed Reply, or `std::nullopt` if more lines are
        *         needed or the line is malformed.
        */
        std::optional<Reply> feed(std::string_view line);
    };
} // namespace FTP::Core

#endif // FTP_CORE_REPLY_HPP
