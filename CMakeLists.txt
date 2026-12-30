cmake_minimum_required(VERSION 3.20)

project(ControlPluginSDK LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O2 -Wall -Wextra")

file(GLOB_RECURSE SDK_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/SDK/*.cpp"
)

set(MINHOOK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/external/minhook")

add_library(ControlPluginSDK STATIC
    ${SDK_SOURCES}
    "${MINHOOK_DIR}/src/buffer.c"
    "${MINHOOK_DIR}/src/hook.c"
    "${MINHOOK_DIR}/src/trampoline.c"
    "${MINHOOK_DIR}/src/hde/hde64.c"
)

target_include_directories(ControlPluginSDK PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${MINHOOK_DIR}/include"
)

target_include_directories(ControlPluginSDK PRIVATE
    "${MINHOOK_DIR}/src"
)

target_compile_definitions(ControlPluginSDK PUBLIC
    MH_STATIC
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

target_link_libraries(ControlPluginSDK PUBLIC
    d3d11
    d3d12
    dxgi
    d2d1
    dwrite
)

# Instalação desativada - remova para habilitar com sintaxe correta
# install(DIRECTORY src/SDK/ DESTINATION include PATTERN "*.h" DESTDIR "include")
