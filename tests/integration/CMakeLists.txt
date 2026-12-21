############################################################################
#
# File: CMakeLists.txt
# Description: Integration tests against the server app on a remote machine.
#
############################################################################

add_executable(FTP_Integration_Tests TestRemoteTransfers.cpp)
target_link_libraries(FTP_Integration_Tests PRIVATE FTP_Remote_Test)

catch_discover_tests(FTP_Integration_Tests
    PROPERTIES LABELS integration
)