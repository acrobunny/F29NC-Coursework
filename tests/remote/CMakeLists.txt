############################################################################
#
# File: CMakeLists.txt
# Description: Shared Catch2 main (with --host, --port, ...) and helpers for
#              the tests that run against a remote server.
#
############################################################################

add_library(FTP_Remote_Test STATIC RemoteMain.cpp)
target_include_directories(FTP_Remote_Test PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(FTP_Remote_Test PUBLIC FTP::Client Catch2::Catch2)

target_compile_definitions(FTP_Remote_Test
    PUBLIC
        FTP_TEST_DEFAULT_HOST="${FTP_TEST_HOST}"
        FTP_TEST_DEFAULT_PORT=${FTP_TEST_PORT}
)