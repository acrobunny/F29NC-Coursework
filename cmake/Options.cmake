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

set(CATCH2_VERSION "3.16.1" CACHE STRING "Catch2 version to find or fetch")