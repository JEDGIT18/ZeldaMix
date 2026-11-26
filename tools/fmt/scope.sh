#!/usr/bin/env bash
# scope.sh TREE OUT_FILE: writes the list of C++ files the style tools own in
# TREE (paths relative to TREE): tracked C++ in mod/src and tools/convert_cli,
# minus what .clang-format-ignore lists (generated files, player_unit/excluded,
# the four files copied from tww). mod/third_party/tww is never in it. Keep the
# filters here, .clang-format-ignore, CPPLINT.cfg and .clang-tidy in step.
set -euo pipefail
tree=$1; out=$2
git -C "$tree" ls-files -- 'mod/src/*.cc' 'mod/src/*.h' \
    'mod/src/*.inc' 'tools/convert_cli/*.cc' 'tools/convert_cli/*.h' \
  | grep -vE '^mod/src/generated/|\.gen\.(h|inc)$|^mod/src/ww_link/player_unit/excluded/' \
  | grep -vE '^mod/src/ww_link/player_unit/engine/(ww_event_flags\.(h|inc)|ww_jgeometry\.h|ww_particle_name\.(h|inc)|ww_particle_name_tables\.inc)$' \
  > "$out"
