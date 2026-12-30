cmake_minimum_required(VERSION 3.24)
project(NoUnderwaterReading VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreadedDLL)

find_package(CommonLibSSE CONFIG REQUIRED)

add_commonlibsse_plugin(${PROJECT_NAME}
    AUTHOR "NoUnderwaterReading"
    SOURCES src/Plugin.cpp
)
target_include_directories(${PROJECT_NAME} PRIVATE src)
target_compile_definitions(${PROJECT_NAME} PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_options(${PROJECT_NAME} PRIVATE
    /W4 /permissive- /Zc:preprocessor /utf-8 "/FI${CMAKE_CURRENT_SOURCE_DIR}/src/PCH.h")
