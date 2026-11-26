# Standalone test harness for the HD asset converter (no game dependencies). Dev use only:
# reads the player's dump, writes into a local cache folder.
cmake_minimum_required(VERSION 3.25)
project(zm_convert CXX)
set(CMAKE_CXX_STANDARD 20)
set(HD_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../mod/src/wwhd_converter")
# The converter's sources in link order (main.cc and png.cc first, then
# these): kept as they are, never sorted; a new file is added at the end.
set(HD_SOURCES
    "${HD_DIR}/yaz0_sarc.cc"
    "${HD_DIR}/bflim_texture.cc"
    "${HD_DIR}/bfres_reader.cc"
    "${HD_DIR}/convert.cc"
    "${HD_DIR}/gamecube_j3d_reader.cc"
    "${HD_DIR}/gx2_texture.cc"
    "${HD_DIR}/item_icons.cc"
    "${HD_DIR}/j3d_writer.cc"
    "${HD_DIR}/skinning.cc"
)
add_executable(zm_convert main.cc png.cc ${HD_SOURCES})
target_include_directories(zm_convert PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../mod/src")
if (MSVC)
    target_compile_options(zm_convert PRIVATE /utf-8 /W3)
endif ()
