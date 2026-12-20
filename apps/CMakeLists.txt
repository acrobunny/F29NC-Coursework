############################################################################
#
# File: CMakeLists.txt
# Description: Applications which use the FTP library for demo purposes
#
############################################################################

add_library(FTP_Apps_Common INTERFACE)
target_include_directories(FTP_Apps_Common INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/common)

add_executable(FTP_Server_App
    server-app/ServerApp.cpp
    server-app/RawReceiver.cpp
)
target_link_libraries(FTP_Server_App PRIVATE FTP::Server FTP_Apps_Common)

add_executable(FTP_Demo
    demo/Demo.cpp
)
target_link_libraries(FTP_Demo PRIVATE FTP::Client FTP_Apps_Common)