############################################################################
#
# File: CMakeLists.txt
# Description: FTP::Client: the client the application uses.
#
############################################################################

add_library(FTP_Client)
add_library(FTP::Client ALIAS FTP_Client)

target_sources(FTP_Client
    PRIVATE
        Client.cpp
        Transfer.cpp
)

target_include_directories(FTP_Client
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_compile_features(FTP_Client PUBLIC cxx_std_17)

target_link_libraries(FTP_Client PUBLIC FTP::Core)