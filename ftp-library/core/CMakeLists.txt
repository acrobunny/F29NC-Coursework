############################################################################
#
# File: CMakeLists.txt
# Description: Shared FTP functionality used by the client and server roles
#
############################################################################

find_package(Boost 1.70 REQUIRED)
find_package(Threads REQUIRED)

add_library(FTP_Core)
add_library(FTP::Core ALIAS FTP_Core)

target_sources(FTP_Core
    PRIVATE
        Command.cpp
        ControlChannel.cpp
        FileTransfer.cpp
        Reply.cpp
)

target_include_directories(FTP_Core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_compile_features(FTP_Core PUBLIC cxx_std_17)
target_compile_definitions(FTP_Core PUBLIC BOOST_ASIO_NO_DEPRECATED)

if(FTP_BUILD_TESTS)
    add_subdirectory(tests)
endif()