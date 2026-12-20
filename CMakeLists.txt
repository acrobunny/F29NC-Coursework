############################################################################
#
# File: CMakeLists.txt
# Description: CMake build script for the FTP library
#
############################################################################
cmake_minimum_required(VERSION 3.25)

project(FTP_Library 
    LANGUAGES CXX
    VERSION 1.0.0
    DESCRIPTION "A C++ library for FTP client functionality"
)

# Global CMake settings
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(cmake/Options.cmake)
include(cmake/CompilerSettings.cmake)
include(cmake/Dependencies.cmake)
include(cmake/Docs.cmake)

add_subdirectory(ftp-library/core)
add_subdirectory(ftp-library/server)
add_subdirectory(ftp-library/client)

if(BUILD_TESTS)
    add_subdirectory(tests/core)
    add_subdirectory(tests/server)
    add_subdirectory(tests/client)
endif()
