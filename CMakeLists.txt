############################################################################
#
# File: CMakeLists.txt
# Description: CMake build script for the FTP library
#
############################################################################
cmake_minimum_required(VERSION 3.15)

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

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# CMake Includes
include(cmake/CompilerSettings.cmake)
include(cmake/Dependencies.cmake)
include(cmake/Docs.cmake)
include(cmake/Options.cmake)

# Library Core
add_subdirectory(ftp-library/core)

# Client Library
add_subdirectory(ftp-library/client)

# Server Library
add_subdirectory(ftp-library/server)

# Applications
add_subdirectory(apps)

if(BUILD_TESTS)
    add_subdirectory(tests)
endif()