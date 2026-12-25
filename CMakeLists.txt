cmake_minimum_required(VERSION 3.10)
project(esp)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(esp SHARED Esp.cpp)
target_compile_options(esp PRIVATE -fvisibility=hidden -O2)
target_link_libraries(esp log)
