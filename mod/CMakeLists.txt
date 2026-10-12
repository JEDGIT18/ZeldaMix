cmake_minimum_required(VERSION 3.25)
project(zeldamix_wwlink CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Dusklight checkout (the player's fork) and the import library its build produced.
set(DUSK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../dusklight" CACHE PATH "Path to the Dusklight source root")
set(DUSK_GAME_EXE "${DUSK_DIR}/build/windows-msvc-relwithdebinfo/dusklight_imports.lib" CACHE FILEPATH
    "Dusklight import library (Windows) the mod links against")
# zeldaret/tww checkout: Wind Waker Link's player code is compiled from it (CC0).
set(TWW_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../tww" CACHE PATH "Path to the zeldaret/tww source root")

add_subdirectory("${DUSK_DIR}/sdk" dusk-sdk EXCLUDE_FROM_ALL)

file(GLOB_RECURSE ZM_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
# Wind Waker player code (tww, namespace ww): built once the port compiles (stage 2).
option(ZM_WW_PLAYER "Compile tww's player code into the mod" OFF)
if (NOT ZM_WW_PLAYER)
    list(FILTER ZM_SOURCES EXCLUDE REGEX "/src/ww/")
endif ()

add_mod(zeldamix_wwlink
    FEATURES game fmt
    SOURCES  ${ZM_SOURCES}
    MOD_JSON mod.json
    RES_DIR  res
)
target_include_directories(zeldamix_wwlink PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}")
