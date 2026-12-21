############################################################################
#
# File: Options.cmake
# Description: CMake build script for managing options
#
############################################################################

option(BUILD_TESTS          "Build the Catch2 unit tests"                         ${PROJECT_IS_TOP_LEVEL})
option(BUILD_DOCS           "Add a 'docs' target that runs Doxygen"               ${PROJECT_IS_TOP_LEVEL})
option(BUILD_SHARED         "Build the components as shared libraries"            OFF)
option(WARNINGS_AS_ERRORS   "Treat compiler (and Doxygen) warnings as errors"     OFF)
option(ENABLE_SANITIZERS    "Enable AddressSanitizer + UBSan (GCC/Clang only)"    OFF)
option(FETCH_DEPENDENCIES   "Download missing dependencies with FetchContent. Turn OFF for offline builds." ON)
option(BUILD_APPS              "Build the demo apps (server app for the Pi, upload/download demo)" OFF)
option(BUILD_INTEGRATION_TESTS "Build the tests and measurements that run against a remote server" OFF)

set(CATCH2_VERSION "3.16.1"   CACHE STRING "Catch2 version to find or fetch")
set(FTP_TEST_HOST "127.0.0.1" CACHE STRING "Server the integration tests run against")
set(FTP_TEST_PORT "2121"      CACHE STRING "That server's FTP port")