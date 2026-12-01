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
# The list must name every .cc in HD_DIR and nothing else (a file left out
# would silently not be built); the glob only checks, the list gives the order.
file(GLOB ZM_HD_FOUND CONFIGURE_DEPENDS RELATIVE "${HD_DIR}" "${HD_DIR}/*.cc")
set(ZM_HD_LISTED "")
foreach(zm_file IN LISTS HD_SOURCES)
    get_filename_component(zm_name "${zm_file}" NAME)
    list(APPEND ZM_HD_LISTED "${zm_name}")
endforeach ()
foreach(zm_file IN LISTS ZM_HD_FOUND)
    if (NOT zm_file IN_LIST ZM_HD_LISTED)
        message(FATAL_ERROR "mod/src/wwhd_converter/${zm_file} is not in HD_SOURCES (tools/convert_cli/CMakeLists.txt): add it to the list")
    endif ()
endforeach ()
foreach(zm_file IN LISTS ZM_HD_LISTED)
    if (NOT zm_file IN_LIST ZM_HD_FOUND)
        message(FATAL_ERROR "mod/src/wwhd_converter/${zm_file} is in HD_SOURCES (tools/convert_cli/CMakeLists.txt) but does not exist")
    endif ()
endforeach ()
add_executable(zm_convert main.cc png.cc ${HD_SOURCES})
target_include_directories(zm_convert PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../mod/src")
if (MSVC)
    target_compile_options(zm_convert PRIVATE /utf-8 /W3)
endif ()
