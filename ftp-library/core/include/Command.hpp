/***************************************************************************
*
* File: Command.hpp
* Author: Ewan Begg
* Description: An FTP command and its conversion to and from a control line.
*
***************************************************************************/

#ifndef FTP_CORE_COMMAND_HPP
#define FTP_CORE_COMMAND_HPP

#include <optional>
#include <string>
#include <string_view>

namespace FTP::Core
{
    /**
    * @ingroup CoreControlChannel
    * @brief One FTP command, e.g. `STOR file.bin`.
    *
    * The client formats commands with formatCommand(); the server parses
    * them with parseCommand().
    */
    struct Command
    {
        /** @brief Command name, always upper case, 1 to 4 letters, e.g. "STOR". */
        std::string action;

        /** @brief Command argument. May be empty and may contain spaces. */
        std::string argument;
    };

    /**
    * @ingroup CoreControlChannel
    * @brief Parse a control line into a Command (server side).
    *
    * Splits on the first space only, so an argument containing spaces is
    * kept whole. The action is converted to upper case.
    *
    * @param line One control line with its CRLF already removed.
    * @return The Command, or `std::nullopt` if the action is empty, longer
    *         than 4 characters, or contains anything but letters.
    */
    std::optional<Command> parseCommand(std::string_view line);

    /**
    * @ingroup CoreControlChannel
    * @brief Format a Command as a control line (client side).
    *
    * @param command The command to format.
    * @return `"ACTION"`, or `"ACTION argument"` when there is an argument.
    *         No CRLF is added; the ControlChannel does that.
    */
    std::string formatCommand(const Command& command);
} // namespace FTP::Core

#endif // FTP_CORE_COMMAND_HPP