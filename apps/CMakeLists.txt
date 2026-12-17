############################################################################
#
# File: examples/CMakeLists.txt
# Description: Two small programs to demonstrate a transfer by hand.
#
############################################################################

add_executable(Server ServerApp.cpp)
target_link_libraries(Server PRIVATE FTP::Server)

add_executable(Client ClientApp.cpp)
target_link_libraries(Client PRIVATE FTP::Client)
