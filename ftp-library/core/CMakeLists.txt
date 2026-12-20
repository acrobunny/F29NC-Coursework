############################################################################
#
# File: CMakeLists.txt
# Description: FTP::Core: shared protocol code used by the client and server.
#
############################################################################

add_library(FTP_Core)
add_library(FTP::Core ALIAS FTP_Core)

target_sources(FTP_Core
    PRIVATE
        Checksum.cpp
        Command.cpp
        ControlChannel.cpp
        DataConnection.cpp
        Reply.cpp
        Result.cpp
)

target_include_directories(FTP_Core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_features(FTP_Core PUBLIC cxx_std_17)

# Asio's error_code overloads also return the error_code for backward
# compatibility; this makes them return void so clang-tidy does not flag
# the ignored copy. Errors are still checked through the error_code.
target_compile_definitions(FTP_Core PUBLIC BOOST_ASIO_NO_DEPRECATED)

# Boost.Asio and Boost.CRC are header-only; Asio needs the platform thread library.
target_link_libraries(FTP_Core PUBLIC Boost::headers Threads::Threads)