/***************************************************************************
*
* File: Reply.hpp
* Author: Ewan Begg
* Description: FTP reply representation, formatting and parsing.
*
***************************************************************************/

#ifndef FTP_REPLY_HPP
#define FTP_REPLY_HPP

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace FTP_Core
{
    /**
    * @brief Represents a reply in the FTP protocol
    */
    struct Reply
    {
        /** @brief Three digit reply code, 100-599 */
        int code;

        /**
        * @brief Reply text lines, without code or separators.
        *
        * Always contains at least one line. More than one line means the
        * reply is sent in multi-line form.
        */
        std::vector<std::string> lines;
    };

    /**
    * @brief Format a Reply for sending on the control channel
    *
    * Single line: `"220 Ready"`
    * Multi-line: the first line uses `"<code>-"`, the last uses `"<code> "`,
    * and lines are joined with CRLF. No trailing CRLF is added. Middle lines
    * that start with a digit are prefixed with a space, so the client cannot 
    * mistake them for the closing line.
    *
    * @param reply The reply to format. Must contain at least one line.
    * @return The formatted reply text.
    */
    std::string formatReply(const Reply& reply);

    /**
    * @brief Incremental parser that assembles Replies from individual lines
    *        (client side).
    *
    * Lines arrive from the socket one at a time, so the parser keeps state
    * between calls until a reply is complete.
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
        /** @brief The pending reply being assembled */
        std::optional<Reply> pending;

    public:
        /**
        * @brief Feed one line into the parser.
        *
        * If no reply is pending, the first three characters are read as the
        * code: a following space completes the reply immediately, a following
        * hyphen starts a multi-line reply. While a reply is pending, the line
        * is appended; a line starting with the same code followed by a space
        * completes it.
        *
        * @param line One line with the trailing CRLF already stripped.
        * @return The completed Reply, or `std::nullopt` if more lines are
        *         needed or the line is malformed.
        */
        std::optional<Reply> feed(const std::string_view line);
    };
} // namespace FTP_Core

#endif // FTP_REPLY_HPP