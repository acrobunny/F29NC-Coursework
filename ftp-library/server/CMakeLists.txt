############################################################################
#
# File: CMakeLists.txt
# Description: FTP server role.
#
############################################################################

add_library(FTP_Server)
add_library(FTP::Server ALIAS FTP_Server)

target_sources(FTP_Server PRIVATE Server.cpp)
target_include_directories(FTP_Server PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_link_libraries(FTP_Server PUBLIC FTP::Core)
