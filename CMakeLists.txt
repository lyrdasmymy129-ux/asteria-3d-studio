cmake_minimum_required(VERSION 3.22.1)
project("asteria_native")

add_library(
    asteria_native
    SHARED
    native-lib.cpp
)

find_library(log-lib log)

target_link_libraries(
    asteria_native
    ${log-lib}
)
