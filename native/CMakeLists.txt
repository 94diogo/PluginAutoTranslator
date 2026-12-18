cmake_minimum_required(VERSION 3.21)

project(PluginAutoTranslator VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")

# CommonLibSSE-NG (alandtse, tag v16.12.0): same checkout as MCMAutoTranslator. SE + AE, no VR.
# CommonLibSSE-NG: the git submodule (extern/CommonLibSSE-NG), or another checkout with -DCOMMONLIB_DIR=...
set(COMMONLIB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../extern/CommonLibSSE-NG" CACHE PATH "CommonLibSSE-NG checkout")
set(ENABLE_SKYRIM_SE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_AE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_VR OFF CACHE BOOL "" FORCE)
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(SKSE_SUPPORT_PATCH_SAFETY OFF CACHE BOOL "" FORCE)
set(COMMONLIB_PREBUILT OFF CACHE BOOL "" FORCE)
set(COMMONLIB_ENABLE_IPO OFF CACHE BOOL "" FORCE)
add_subdirectory(${COMMONLIB_DIR} ${CMAKE_BINARY_DIR}/commonlib EXCLUDE_FROM_ALL)
include(${COMMONLIB_DIR}/cmake/CommonLibSSE.cmake)

find_package(spdlog CONFIG REQUIRED)
find_package(ZLIB REQUIRED)

add_commonlibsse_plugin(PluginAutoTranslator
    AUTHOR "SirTanejo"
    USE_ADDRESS_LIBRARY
    SOURCES
        src/main.cpp
        src/Text.cpp
        src/Engine.cpp
        src/Plugins.cpp
        src/Translate.cpp
        src/Output.cpp
        src/Worker.cpp)

target_include_directories(PluginAutoTranslator PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(PluginAutoTranslator PRIVATE spdlog::spdlog ZLIB::ZLIB)
target_precompile_headers(PluginAutoTranslator PRIVATE src/PCH.h)
target_compile_definitions(PluginAutoTranslator PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_options(PluginAutoTranslator PRIVATE /W4 /permissive- /Zc:preprocessor /utf-8)


