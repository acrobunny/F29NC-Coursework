/***************************************************************************
*
* File: RemoteMain.cpp
* Author: Ewan Begg
* Description: Catch2 main for the remote tests: adds options such as
*              --host and --port to Catch2's own command line.
*
***************************************************************************/

#include <catch2/catch_session.hpp>

#include "RemoteOptions.hpp"

namespace RemoteTests
{
    RemoteOptions& remoteOptions()
    {
        static RemoteOptions options;
        return options;
    }
} // namespace RemoteTests

int main(int argumentCount, char* arguments[])
{
    Catch::Session session;
    RemoteTests::RemoteOptions& options = RemoteTests::remoteOptions();

    /* Catch2's own options (test names, tags, reporters...) all still work */
    using Catch::Clara::Opt;
    const auto commandLine = session.cli()
        | Opt(options.host, "address")["--host"]("FTP server to test against (default 127.0.0.1)")
        | Opt(options.port, "port")["--port"]("Server's FTP port (default 2121)")
        | Opt(options.rawPort, "port")["--raw-port"]("Server app's raw TCP baseline port (default 2122)")
        | Opt(options.output, "folder")["--output"]("Folder for measurement CSV files (default results)")
        | Opt(options.runs, "count")["--runs"]("Repeats for the delay measurement (default 30)")
        | Opt(options.repeats, "count")["--repeats"]("Repeats per size for throughput and overhead (default 3)")
        | Opt(options.maxSizeMiB, "MiB")["--max-size"]("Largest file size measured (default 64)")
        | Opt(options.networkInterface, "name")["--interface"]("Interface for byte counters (default eth0)");
    session.cli(commandLine);

    int exitCode = session.applyCommandLine(argumentCount, arguments);
    if (exitCode == 0)
    {
        exitCode = session.run();
    }
    return exitCode;
}