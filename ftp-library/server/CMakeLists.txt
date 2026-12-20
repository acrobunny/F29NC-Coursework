############################################################################
#
# File: CMakeLists.txt
# Description: FTP::Server: the server the device application runs.
#
############################################################################

add_library(FTP_Server)
add_library(FTP::Server ALIAS FTP_Server)

target_sources(FTP_Server
    PRIVATE
        RootDirectory.cpp
        Server.cpp
        Session.cpp
)

target_include_directories(FTP_Server
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_compile_features(FTP_Server PUBLIC cxx_std_17)

target_link_libraries(FTP_Server PUBLIC FTP::Core)