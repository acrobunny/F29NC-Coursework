/***************************************************************************
*
* File: CommandLine.hpp
* Author: Ewan Begg
* Description: A small reader for "--name value" command line options,
*              shared by the demonstration apps.
*
***************************************************************************/

#ifndef FTP_APPS_COMMAND_LINE_HPP
#define FTP_APPS_COMMAND_LINE_HPP

#include <charconv>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>

namespace FTP::Apps
{
    /**
    * @brief Options given as "--name value" pairs, plus "--help".
    */
    class CommandLine
    {
    private:
        /** @brief Each option's value, by name (including the leading "--"). */
        std::map<std::string, std::string> options;

        /** @brief Whether "--help" or "-h" was given. */
        bool helpRequested = false;

    public:
        /**
        * @brief Read the options.
        *
        * @param argumentCount main()'s argc.
        * @param arguments main()'s argv.
        * @throws std::invalid_argument if an option has no value.
        */
        CommandLine(int argumentCount, char* arguments[])
        {
            int index = 1;
            while (index < argumentCount)
            {
                const std::string name = arguments[index];

                if (name == "--help" || name == "-h")
                {
                    helpRequested = true;
                    index += 1;
                }
                else if (index + 1 < argumentCount)
                {
                    options[name] = arguments[index + 1];
                    index += 2;
                }
                else
                {
                    throw std::invalid_argument("Option " + name + " needs a value");
                }
            }
        }

        /** @brief Whether help was asked for. */
        bool wantsHelp() const
        {
            return helpRequested;
        }

        /** @brief Whether an option was given. */
        bool has(const std::string& name) const
        {
            return options.count(name) > 0;
        }

        /** @brief An option's value, or @p fallback if it was not given. */
        std::string text(const std::string& name, const std::string& fallback = "") const
        {
            const auto found = options.find(name);
            return found != options.end() ? found->second : fallback;
        }

        /**
        * @brief A port option, or @p fallback if it was not given.
        *
        * @throws std::invalid_argument if the value is not a number from 0 to 65535.
        */
        std::uint16_t port(const std::string& name, std::uint16_t fallback) const
        {
            std::uint16_t value = fallback;
            if (has(name))
            {
                const std::string given = text(name);
                const std::from_chars_result parsed = std::from_chars(given.data(), given.data() + given.size(), value);
                if (parsed.ec != std::errc() || parsed.ptr != given.data() + given.size())
                {
                    throw std::invalid_argument(name + " must be a port number, not \"" + given + "\"");
                }
            }
            return value;
        }
    };
} // namespace FTP::Apps

#endif // FTP_APPS_COMMAND_LINE_HPP