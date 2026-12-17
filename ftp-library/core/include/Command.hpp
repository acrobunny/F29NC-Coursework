/***************************************************************************
*
* File: Command.hpp
* Author: Ewan Begg
* Description: Converts between a single control line and a structured Command.
*
***************************************************************************/

#ifndef FTP_COMMAND_HPP
#define FTP_COMMAND_HPP

#include <optional>
#include <string>
#include <string_view>

namespace FTP_Core
{
    /**
    * @brief A single FTP command.
    */
    struct Command
    {
        /** @brief Command name, always uppercase */
        std::string action;

        /** @brief Command argument. May be empty and may contain spaces. */
        std::string argument;
    };

    /**
    * @brief Parse a control-channel line into a Command.
    *
    * Splits on the first space only, so arguments containing spaces are kept
    * intact. The action is uppercased, so `retr` and `RETR` are the same.
    *
    * @param line One command line with the trailing CRLF already stripped.
    * @return The parsed Command, or `std::nullopt` if the action is empty,
    *         longer than 4 characters, or contains anything but letters.
    */
    std::optional<Command> parseCommand(std::string_view line);

    /**
    * @brief Format a Command as a control-channel line.
    *
    * Produces `"ACTION"` when the argument is empty, otherwise
    * `"ACTION argument"`.
    *
    * @param command The command to format.
    * @return The formatted line without a line terminator.
    */
    std::string formatCommand(const Command& command);
} // namespace FTP_Core

#endif // FTP_COMMAND_HPP