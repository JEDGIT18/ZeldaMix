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

# The mod's sources in link order. Static initialisers of different units
# run in this order, so the list is kept as it is (never sorted); a new
# file is added at the end, and the build is proven like any other change.
set(ZM_SOURCES
    src/debug_dump.cc
    src/devdemodump.cc
    src/devlog.cc
    src/devpad.cc
    src/devstall.cc
    src/devstick.cc
    src/hd/archive.cc
    src/hd/bflim.cc
    src/hd/bfres.cc
    src/hd/convert.cc
    src/hd/gc_j3d.cc
    src/hd/gx2.cc
    src/hd/item_icons.cc
    src/hd/j3d.cc
    src/hd/skin.cc
    src/hooks.cc
    src/link/hd_link.cc
    src/mod.cc
    src/panel.cc
    src/state.cc
    src/ww/battle_music.cc
    src/ww/bridge.cc
    src/ww/particle_tu.cc
    src/ww/player_tu.cc
    src/ww/resources.cc
    src/ww/sound.cc
    src/ww/tp_arrow.cc
    src/ww/tp_bomb.cc
    src/ww/tp_boomerang.cc
    src/ww/tp_camera.cc
    src/ww/tp_charm.cc
    src/ww/tp_charm_boss.cc
    src/ww/tp_collect.cc
    src/ww/tp_dekuleaf.cc
    src/ww/tp_fanfare.cc
    src/ww/tp_fishing.cc
    src/ww/tp_goroncatch.cc
    src/ww/tp_grab.cc
    src/ww/tp_guard.cc
    src/ww/tp_hammer.cc
    src/ww/tp_hookactor.cc
    src/ww/tp_horse_story.cc
    src/ww/tp_launch.cc
    src/ww/tp_lift.cc
    src/ww/tp_magic.cc
    src/ww/tp_magicarrows.cc
    src/ww/tp_parry.cc
    src/ww/tp_ring.cc
    src/ww/tp_shade_lab.cc
    src/ww/tp_shade_lessons.cc
    src/ww/tp_shade_text.cc
    src/ww/tp_sumo.cc
    src/ww/tp_sw_ball.cc
    src/ww/tp_telescope.cc
    src/ww/tp_throwdmg.cc
    src/ww/tp_voices.cc
    src/ww/tp_wolf.cc
    src/ww/ww_attention.cc
    src/ww/ww_lockon_camera.cc
)

add_mod(zeldamix_wwlink
    FEATURES game fmt
    SOURCES  ${ZM_SOURCES}
    MOD_JSON mod.json
    RES_DIR  res
)
target_include_directories(zeldamix_wwlink PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}")
# Dusklight's own settings (dusk/settings.h: the Quick Transform setting), for ww/tp_wolf.cc only
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/src/ww/tp_wolf.cc" PROPERTIES INCLUDE_DIRECTORIES "${DUSK_DIR}/src")
