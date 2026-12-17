############################################################################
#
# File: tests/CMakeLists.txt
# Description: Control channel tests and end-to-end transfer tests.
#
############################################################################

if(NOT TARGET Catch2::Catch2WithMain)
    find_package(Catch2 3 REQUIRED)
endif()

add_executable(FTP_Tests
    Test_ControlChannel.cpp
    Test_EndToEnd.cpp
)

target_link_libraries(FTP_Tests PRIVATE FTP::Server FTP::Client Catch2::Catch2WithMain)

include(Catch)
catch_discover_tests(FTP_Tests)
