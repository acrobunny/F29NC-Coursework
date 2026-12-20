############################################################################
#
# File: CMakeLists.txt
# Description: Integration tests against the server app on a remote machine.
#
############################################################################

add_executable(ftp_integration_tests TestRemoteTransfers.cpp)
target_link_libraries(ftp_integration_tests PRIVATE ftp_remote_test_main)

catch_discover_tests(ftp_integration_tests
    EXTRA_ARGS --host ${FTP_TEST_HOST} --port ${FTP_TEST_PORT}
    PROPERTIES LABELS integration
)