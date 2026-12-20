############################################################################
#
# File: CMakeLists.txt
# Description: Acceptance tests for the Client component.
#
############################################################################

add_executable(FTP_Client_Tests
    TestClient.cpp
    TestClientTransfer.cpp
)

target_link_libraries(FTP_Client_Tests PRIVATE FTP::Client Catch2::Catch2WithMain)

include(Catch)
catch_discover_tests(FTP_Client_Tests)
