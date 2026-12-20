############################################################################
#
# File: CMakeLists.txt
# Description: Acceptance tests for the Client component.
#
############################################################################

add_executable(FTP_Client_Tests
    TestClient.cpp
    TestTransfer.cpp
)

target_include_directories(FTP_Client_Tests
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../core
        ${CMAKE_CURRENT_SOURCE_DIR}/../server
)

target_link_libraries(FTP_Client_Tests PRIVATE FTP::Client FTP::Server Catch2::Catch2WithMain)

catch_discover_tests(FTP_Client_Tests)