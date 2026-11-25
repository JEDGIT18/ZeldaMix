#!/usr/bin/env bash
# scope.sh TREE OUT_FILE: writes the list of C++ files the style tools own in
# TREE (paths relative to TREE): tracked C++ in mod/src and tools/convert_cli,
# minus what .clang-format-ignore lists (generated files, compat/excluded, the
# four files copied from tww). mod/ww/tww is never in it. Keep the filters
# here, .clang-format-ignore, CPPLINT.cfg and .clang-tidy in step.
# Also takes the .cc / .h names of a later file rename.
set -euo pipefail
tree=$1; out=$2
git -C "$tree" ls-files -- 'mod/src/*.cpp' 'mod/src/*.hpp' 'mod/src/*.inc' \
    'mod/src/*.cc' 'mod/src/*.h' \
    'tools/convert_cli/*.cpp' 'tools/convert_cli/*.cc' \
    'tools/convert_cli/*.hpp' 'tools/convert_cli/*.h' \
  | grep -vE '^mod/src/gen/|\.gen\.(hpp|h|inc)$|^mod/src/ww/compat/excluded/' \
  | grep -vE '^mod/src/ww/compat/(ww_event_flags\.(hpp|h|inc)|ww_jgeometry\.(hpp|h)|ww_particle_name\.(hpp|h|inc)|ww_particle_name_tables\.inc)$' \
  > "$out"
