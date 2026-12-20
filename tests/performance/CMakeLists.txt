############################################################################
#
# File: CMakeLists.txt
# Description: Performance measurements against the server app on a remote
#              machine. Each writes a CSV; tools/plot_results.py graphs them.
#
# Not registered with CTest: they take minutes and are run by hand, e.g.
#     ftp_perf_throughput --host 192.168.0.10 --output results
#
############################################################################

foreach(measurement delay throughput overhead)
    string(SUBSTRING ${measurement} 0 1 first)
    string(TOUPPER ${first} first)
    string(SUBSTRING ${measurement} 1 -1 rest)

    add_executable(FTP_Perf_${measurement} Test${first}${rest}.cpp)
    target_link_libraries(FTP_Perf_${measurement} PRIVATE FTP_Remote_Test)
endforeach()