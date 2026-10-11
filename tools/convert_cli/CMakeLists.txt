# Standalone test harness for the HD asset converter (no game dependencies). Dev use only:
# reads the player's dump, writes into a local cache folder.
cmake_minimum_required(VERSION 3.25)
project(zm_convert CXX)
set(CMAKE_CXX_STANDARD 20)
set(HD_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../mod/src/hd")
file(GLOB HD_SOURCES CONFIGURE_DEPENDS "${HD_DIR}/*.cpp")
add_executable(zm_convert main.cpp png.cpp ${HD_SOURCES})
target_include_directories(zm_convert PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../mod/src")
if (MSVC)
    target_compile_options(zm_convert PRIVATE /utf-8 /W3)
endif ()
