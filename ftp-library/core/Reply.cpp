/***************************************************************************
*
* File: Reply.cpp
* Author: Ewan Begg
* Description: Implementation of FTP reply formatting and parsing.
*
***************************************************************************/

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <utility>

#include "Reply.hpp"

namespace FTP_Core
{
    namespace
    {
        /* Number of characters in a reply code */
        constexpr std::size_t CODE_LENGTH = 3;

        /* Line separator used on the control channel */
        constexpr std::string_view CRLF = "\r\n";

        /*
         * Parse the reply code at the start of a line.
         * Returns the code (100-599), or nothing if the line does not start
         * with three digits whose first digit is a valid reply class (1-5).
         */
        std::optional<std::uint16_t> parseCode(std::string_view line)
        {
            std::optional<std::uint16_t> code = std::nullopt;

            /* Check if the line is long enough to contain a code */
            if (line.size() >= CODE_LENGTH)
            {
                /* Check if all characters in the code are digits */
                if (std::all_of(line.begin(), line.begin() + CODE_LENGTH,
                [](char character)
                {
                    return std::isdigit(static_cast<unsigned char>(character)) != 0;
                }))
                {
                    /* Check the first digit is a valid reply class (1-5) */
                    if (line[0] >= '1' && line[0] <= '5')
                    {
                        /* Convert the first three characters to an integer code */
                        code = static_cast<std::uint16_t>((line[0] - '0') * 100 + (line[1] - '0') * 10 + (line[2] - '0'));
                    }
                }
            }
            return code;
        }

        /*
         * Return the text after "<code><separator>", or an empty string if
         * the line is only the code.
         */
        std::string textAfterCode(std::string_view line)
        {
            std::string text{};

            if (line.size() >= CODE_LENGTH + 1)
            {
                text = std::string(line.substr(CODE_LENGTH + 1));
            }
            return text;
        }

        /*
         * Check whether a line's separator ends a reply: the line is only the
         * code, or the code is followed by a space. The size check comes first
         * so a short line is never read past its end.
         */
        bool isFinalLine(std::string_view line)
        {
            return line.size() == CODE_LENGTH ||
                   (line.size() > CODE_LENGTH && line[CODE_LENGTH] == ' ');
        }
    } // namespace

    std::string formatReply(const Reply& reply)
    {
        /* Convert the reply code to a string */
        const std::string code = std::to_string(reply.code);
        std::string formattedReply{};

        /* Check if the reply has any lines */
        if (reply.lines.empty())
        {
            formattedReply = code + ' ';
        }
        /* Check if the reply has only one line */
        else if (reply.lines.size() == 1)
        {
            formattedReply = code + ' ' + reply.lines.front();
        }
        /* Handle multi-line replies */
        else
        {
            /* Format the first line of the multi-line reply */
            formattedReply = code + '-' + reply.lines.front();

            /* Format the middle lines of the multi-line reply */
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

            /* Format the last line of the multi-line reply */
            formattedReply += CRLF;
            formattedReply += code + ' ' + reply.lines.back();
        }

        return formattedReply;
    }

    std::optional<Reply> ReplyParser::feed(const std::string_view line)
    {
        std::optional<Reply> result = std::nullopt;

        if (pending)
        {
            const auto code = parseCode(line);

            /* Check if the line is the closing line of the multi-line reply */
            if (isFinalLine(line) && code == pending->code)
            {
                pending->lines.push_back(textAfterCode(line));
                result = std::move(pending);

                /* Moving out of an optional does not empty it, so reset it */
                pending.reset();
            }
            else
            {
                /* Add the line to the pending multi-line reply */
                pending->lines.push_back(std::string(line));
            }
        }
        else
        {
            /* Parse the line and check if it's a new reply */
            const auto code = parseCode(line);
            if (code)
            {
                /* Check if the line is the start of a multi-line reply */
                if (line.size() > CODE_LENGTH && line[CODE_LENGTH] == '-')
                {
                    /* Start a new multi-line reply */
                    pending = Reply{*code, {textAfterCode(line)}};
                }
                /* Handle single-line replies; anything else is malformed */
                else if (isFinalLine(line))
                {
                    result = Reply{*code, {textAfterCode(line)}};
                }
            }
        }

        return result;
    }
} // namespace FTP_Core