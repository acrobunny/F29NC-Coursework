############################################################################
#
# File: CMakeLists.txt
# Description: Acceptance tests for the Core component.
#
############################################################################

add_executable(FTP_Core_Tests
    TestControlChannel.cpp
    TestFileTransfer.cpp
    TestErrorsAndSettings.cpp
)

target_link_libraries(FTP_Core_Tests PRIVATE FTP::Core Catch2::Catch2WithMain)

include(Catch)
catch_discover_tests(FTP_Core_Tests)
