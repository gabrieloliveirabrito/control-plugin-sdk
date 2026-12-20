
cmake_minimum_required(VERSION 3.20)

project(ControlPluginSDK LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(ControlPluginSDK SHARED
    src/plugin.cpp
)

target_compile_definitions(ControlPluginSDK PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

target_compile_options(ControlPluginSDK PRIVATE
    -O2
    -Wall
    -Wextra
)

target_link_options(ControlPluginSDK PRIVATE
    -static
    -static-libgcc
    -static-libstdc++
)

set_target_properties(ControlPluginSDK PROPERTIES
    PREFIX ""
    SUFFIX ".dll"
)

target_include_directories(ControlPluginSDK PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)