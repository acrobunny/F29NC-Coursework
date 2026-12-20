/***************************************************************************
*
* File: Reply.cpp
* Author: Ewan Begg
* Description: Formatting and parsing FTP replies.
*
***************************************************************************/

#include <algorithm>
#include <cctype>
#include <utility>

#include "Reply.hpp"

namespace FTP::Core
{
    namespace
    {
        /* Number of characters in a reply code */
        constexpr std::size_t CODE_LENGTH = 3;

        /* Line separator used on the control channel */
        constexpr std::string_view CRLF = "\r\n";

        /*
         * Read the reply code at the start of a line: three digits, the first
         * being a valid reply kind (1-5). Returns nothing if there is none.
         */
        std::optional<std::uint16_t> parseCode(std::string_view line)
        {
            std::optional<std::uint16_t> code = std::nullopt;

            if (line.size() >= CODE_LENGTH)
            {
                const bool allDigits = std::all_of(line.begin(), line.begin() + CODE_LENGTH,
                [](char character)
                {
                    return std::isdigit(static_cast<unsigned char>(character)) != 0;
                });

                if (allDigits && line[0] >= '1' && line[0] <= '5')
                {
                    code = static_cast<std::uint16_t>((line[0] - '0') * 100 + (line[1] - '0') * 10 + (line[2] - '0'));
                }
            }

            return code;
        }

        /* The text after "<code><separator>", or empty if the line is only the code */
        std::string textAfterCode(std::string_view line)
        {
            std::string text{};

            if (line.size() > CODE_LENGTH)
            {
                text = std::string(line.substr(CODE_LENGTH + 1));
            }

            return text;
        }

        /*
         * True if the line's separator ends a reply: the line is only the code,
         * or the code is followed by a space. The size check comes first so a
         * short line is never read past its end.
         */
        bool isFinalLine(std::string_view line)
        {
            return line.size() == CODE_LENGTH
                || (line.size() > CODE_LENGTH && line[CODE_LENGTH] == ' ');
        }
    } // namespace

    std::string formatReply(const Reply& reply)
    {
        const std::string code = std::to_string(reply.code);
        std::string formattedReply{};

        if (reply.lines.size() <= 1)
        {
            formattedReply = code + ' ' + (reply.lines.empty() ? std::string() : reply.lines.front());
        }
        else
        {
            formattedReply = code + '-' + reply.lines.front();

            for (std::size_t lineIndex = 1; lineIndex + 1 < reply.lines.size(); ++lineIndex)
            {
                const std::string& line = reply.lines[lineIndex];
                formattedReply += CRLF;

                /* RFC 959 4.2: pad middle lines that start with a digit, so the
                   client cannot mistake them for the closing line */
                if (!line.empty() && std::isdigit(static_cast<unsigned char>(line.front())) != 0)
                {
                    formattedReply += ' ';
                }
                formattedReply += line;
            }

            formattedReply += CRLF;
            formattedReply += code + ' ' + reply.lines.back();
        }

        return formattedReply;
    }

    std::optional<Reply> ReplyParser::feed(std::string_view line)
    {
        std::optional<Reply> result = std::nullopt;
        const std::optional<std::uint16_t> code = parseCode(line);

        if (pending)
        {
            /* The reply ends on a line with the same code followed by a space */
            if (code == pending->code && isFinalLine(line))
            {
                pending->lines.push_back(textAfterCode(line));
                result = std::move(pending);

                /* Moving out of an optional does not empty it */
                pending.reset();
            }
            else
            {
                pending->lines.emplace_back(line);
            }
        }
        else if (code)
        {
            if (line.size() > CODE_LENGTH && line[CODE_LENGTH] == '-')
            {
                pending = Reply{*code, {textAfterCode(line)}};
            }
            else if (isFinalLine(line))
            {
                result = Reply{*code, {textAfterCode(line)}};
            }
        }

        return result;
    }
} // namespace FTP::Core