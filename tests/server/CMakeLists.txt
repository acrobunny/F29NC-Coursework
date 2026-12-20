############################################################################
#
# File: CMakeLists.txt
# Description: Acceptance tests for the Server component.
#
############################################################################

add_executable(FTP_Server_Tests
    TestServer.cpp
    TestSession.cpp
    TestRootDirectory.cpp
)

target_link_libraries(FTP_Server_Tests PRIVATE FTP::Server Catch2::Catch2WithMain)

include(Catch)
catch_discover_tests(FTP_Server_Tests)
