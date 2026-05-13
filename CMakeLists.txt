cmake_minimum_required(VERSION 3.16)
project(NeuroSync LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(neuro_sync
    src/main.cpp
)

target_include_directories(neuro_sync PRIVATE include)

if(UNIX)
    target_compile_options(neuro_sync PRIVATE -Wall -Wextra -Wpedantic)
endif()