############################################################################
#
# File: CMakeLists.txt
# Description: FTP client role.
#
############################################################################

add_library(FTP_Client)
add_library(FTP::Client ALIAS FTP_Client)

target_sources(FTP_Client PRIVATE Client.cpp)
target_include_directories(FTP_Client PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_link_libraries(FTP_Client PUBLIC FTP::Core)
