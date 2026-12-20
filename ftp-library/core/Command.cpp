/***************************************************************************
*
* File: Command.cpp
* Author: Ewan Begg
* Description: Conversion of FTP commands to and from control lines.
*
***************************************************************************/

#include <algorithm>
#include <cctype>

#include "Command.hpp"

namespace FTP::Core
{
    namespace
    {
        /* Longest command name allowed by RFC 959 (commands are 3 or 4 letters) */
        constexpr std::size_t MAX_ACTION_LENGTH = 4;

        /* True if every character is an ASCII letter */
        bool isAlphaOnly(std::string_view text)
        {
            return std::all_of(text.begin(), text.end(),
            [](unsigned char character)
            {
                return std::isalpha(character) != 0;
            });
        }

        /* Upper-case copy of a string */
        std::string toUpper(std::string_view text)
        {
            std::string result(text);
            std::transform(result.begin(), result.end(), result.begin(),
            [](unsigned char character)
            {
                return static_cast<char>(std::toupper(character));
            });
            return result;
        }
    } // namespace

    std::optional<Command> parseCommand(std::string_view line)
    {
        std::optional<Command> result = std::nullopt;

        /* Split on the first space: action before it, argument after it */
        const std::size_t space = line.find(' ');
        const std::string_view action = line.substr(0, space);
        const std::string_view argument =
            (space == std::string_view::npos) ? std::string_view{} : line.substr(space + 1);

        if (!action.empty() && action.size() <= MAX_ACTION_LENGTH && isAlphaOnly(action))
        {
            result = Command{toUpper(action), std::string(argument)};
        }

        return result;
    }

    std::string formatCommand(const Command& command)
    {
        /* The action is always sent; the argument only when there is one */
        std::string formattedCommand = command.action;

        if (!command.argument.empty())
        {
            formattedCommand += ' ' + command.argument;
        }

        return formattedCommand;
    }
} // namespace FTP::Core