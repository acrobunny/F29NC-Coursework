############################################################################
#
# File: Dependencies.cmake
# Description: CMake build script for managing dependencies
#
############################################################################

find_package(Boost 1.70 REQUIRED)
find_package(Threads REQUIRED)

if(NOT BUILD_TESTS AND NOT BUILD_INTEGRATION_TESTS)
    return()
endif()

find_package(Catch2 ${CATCH2_VERSION} QUIET)

if(Catch2_FOUND)
    message(STATUS "CMake: using installed Catch2 ${Catch2_VERSION}")
elseif(FETCH_DEPENDENCIES)
    message(STATUS "CMake: fetching Catch2 v${CATCH2_VERSION}")
    include(FetchContent)
    FetchContent_Declare(Catch2
        GIT_REPOSITORY   https://github.com/catchorg/Catch2.git
        GIT_TAG          v${CATCH2_VERSION}
        GIT_SHALLOW      TRUE
        SYSTEM
        EXCLUDE_FROM_ALL
    )
    FetchContent_MakeAvailable(Catch2)
    list(APPEND CMAKE_MODULE_PATH "${catch2_SOURCE_DIR}/extras")
else()
    message(FATAL_ERROR
        "CMake: Catch2 ${CATCH2_VERSION} not found and FETCH_DEPENDENCIES is OFF.\n"
        "Either install Catch2 (and add it to CMAKE_PREFIX_PATH), enable FETCH_DEPENDENCIES, "
        "or configure with -DBUILD_TESTS=OFF.")
endif()

include(Catch)
enable_testing()