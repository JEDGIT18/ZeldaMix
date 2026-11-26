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
    src/dev_tools/tp_link_material_dump.cc
    src/dev_tools/demo_dump.cc
    src/dev_tools/dev_log.cc
    src/dev_tools/pad_script.cc
    src/dev_tools/stall_watchdog.cc
    src/dev_tools/keyboard_stick.cc
    src/wwhd_converter/yaz0_sarc.cc
    src/wwhd_converter/bflim_texture.cc
    src/wwhd_converter/bfres_reader.cc
    src/wwhd_converter/convert.cc
    src/wwhd_converter/gamecube_j3d_reader.cc
    src/wwhd_converter/gx2_texture.cc
    src/wwhd_converter/item_icons.cc
    src/wwhd_converter/j3d_writer.cc
    src/wwhd_converter/skinning.cc
    src/tp_player_hooks.cc
    src/hd_link.cc
    src/mod.cc
    src/mods_menu_panel.cc
    src/mod_state.cc
    src/ww_link/audio/battle_music.cc
    src/ww_link/tp_bridge.cc
    src/ww_link/particle_unit.cc
    src/ww_link/player_unit.cc
    src/ww_link/resources.cc
    src/ww_link/audio/sound.cc
    src/ww_link/ww_items/arrows.cc
    src/ww_link/ww_items/bombs.cc
    src/ww_link/ww_items/boomerang.cc
    src/ww_link/camera/item_cameras.cc
    src/ww_link/ww_items/heros_charm.cc
    src/ww_link/ww_items/heros_charm_boss_bar.cc
    src/ww_link/link_switch_button.cc
    src/ww_link/ww_items/deku_leaf.cc
    src/ww_link/audio/item_get_fanfare.cc
    src/ww_link/tp_items/fishing_rod.cc
    src/ww_link/tp_world/goron_catch.cc
    src/ww_link/moves/forced_grab.cc
    src/ww_link/moves/guard_query.cc
    src/ww_link/ww_items/skull_hammer.cc
    src/ww_link/ww_items/hookshot_on_actors.cc
    src/ww_link/tp_world/epona_story.cc
    src/ww_link/tp_world/goron_launch.cc
    src/ww_link/moves/lift.cc
    src/ww_link/ww_items/magic_meter.cc
    src/ww_link/ww_items/magic_arrows.cc
    src/ww_link/moves/parry.cc
    src/ww_link/ww_items/item_ring.cc
    src/ww_link/cutscenes/heros_shade_lab.cc
    src/ww_link/cutscenes/heros_shade_lessons.cc
    src/ww_link/cutscenes/heros_shade_text.cc
    src/ww_link/tp_world/sumo.cc
    src/ww_link/tp_world/switch_ball.cc
    src/ww_link/ww_items/telescope.cc
    src/ww_link/tp_world/throw_damage.cc
    src/ww_link/audio/tp_link_voices.cc
    src/ww_link/tp_world/wolf_transform.cc
    src/ww_link/camera/lock_on_arrow.cc
    src/ww_link/camera/lock_on_camera.cc
)
# The list must name every .cc under src/ and nothing else: a file left out
# would silently not be built. The glob only checks; the list above gives the
# order.
file(GLOB_RECURSE ZM_FOUND CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}"
     "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cc")
foreach(zm_file IN LISTS ZM_FOUND)
    if (NOT zm_file IN_LIST ZM_SOURCES)
        message(FATAL_ERROR "mod/${zm_file} is not in ZM_SOURCES (mod/CMakeLists.txt): add it to the list")
    endif ()
endforeach ()
foreach(zm_file IN LISTS ZM_SOURCES)
    if (NOT zm_file IN_LIST ZM_FOUND)
        message(FATAL_ERROR "mod/${zm_file} is in ZM_SOURCES (mod/CMakeLists.txt) but does not exist")
    endif ()
endforeach ()

add_mod(zeldamix_wwlink
    FEATURES game fmt
    SOURCES  ${ZM_SOURCES}
    MOD_JSON mod.json
    RES_DIR  res
)
target_include_directories(zeldamix_wwlink PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}")
# Dusklight's own settings (dusk/settings.h: the Quick Transform setting), for
# ww_link/tp_world/wolf_transform.cc only
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/src/ww_link/tp_world/wolf_transform.cc" PROPERTIES INCLUDE_DIRECTORIES "${DUSK_DIR}/src")
