# ZeldaMix code style

ZeldaMix's own code follows the Google style guides, with the exceptions listed
below. Every exception has a reason; most are there because the code must
behave exactly as before, or because it copies the shape of the game's own API.

## 1. The guides

| Language | Guide | Version used |
|---|---|---|
| C++ | Google C++ Style Guide, <https://google.github.io/styleguide/cppguide.html> | as fetched on 2026-11-25 |
| Python | Google Python Style Guide, <https://google.github.io/styleguide/pyguide.html> | as fetched on 2026-11-25 |

Section names below ("Line Length", "Static and Global Variables") are the
guides' own headings.

## 2. What the rules cover

| Part | Treated as |
|---|---|
| `mod/src/**` (`.cc`, `.h`, `.inc`) and `tools/convert_cli/*.cc` | our C++: formatted and linted (170 files: 61 `.cc`, 28 `.h`, 81 `.inc`) |
| `tools/*.py`, `tools/fmt/*.py` | our Python: formatted and linted |
| `mod/src/generated/*`, `*.gen.h`, `*.gen.inc` | generated: change the generator in `tools/`, never the output |
| `mod/third_party/tww/**` | vendored zeldaret/tww: keeps its own style; only the port tools (`tools/ww_*.py`) write there |
| `mod/src/ww_link/player_unit/excluded/**` | tww's player parts the build leaves out, kept for reference |
| `mod/src/ww_link/player_unit/engine/ww_event_flags.inc`, `ww_particle_name.inc`, `ww_particle_name_tables.inc`, `ww_jgeometry.h` | copied from tww (CC0) as data tables: tww's layout and tww's names. Their file names follow our rules and `ww_jgeometry.h` has a guard |
| `sheets/*.json` | data |

`tools/fmt/scope.sh`, `.clang-format-ignore`, `CPPLINT.cfg` (with the ones in
`mod/`, `mod/src/`, `mod/src/ww_link/`, `mod/src/ww_link/player_unit/` and
`mod/src/ww_link/player_unit/engine/`) and `.clang-tidy` all draw this line;
keep them in step. (cpplint matches `exclude_files` against the folder or
file one level below the `CPPLINT.cfg`, so the files left out of `engine/`
are listed in the cfg of that folder.)

What each folder holds: README.md, "Source layout". Names renamed by the
style work (folders, files and every name visible outside one function):
`docs/RENAMES.tsv`, old name to new name.

## 3. How to check a change

Run from the repository root (Git Bash). Lint the committed content (a fresh
checkout): a work tree with CRLF endings gives false whitespace findings.

**Format** (clang-format 22.1.3, from the Visual Studio 2026 Build Tools'
`VC\Tools\Llvm\x64\bin`; another binary: set `CLANG_FORMAT`). An older
clang-format refuses `.clang-format`.

    bash tools/fmt/fmt.sh         # formats our C++ in place
    bash tools/fmt/fmtcheck.sh    # changes nothing

`fmtcheck.sh` prints "fmtcheck: clean (170 files)" today.

`fmt.sh` is more than clang-format: before it, `prep_comments.py` moves
trailing comments that do not fit in 80 columns above their line; after it,
`postwrap.py` wraps the list and table comment lines clang-format leaves
alone. Both change comments only.

**cpplint** (2.0.2, `pip install cpplint==2.0.2`):

    cpplint --recursive --quiet --extensions=cc,h,inc mod tools/convert_cli

Today it reports 0 findings (the `NOLINT` places are listed in section 4.3).
A change must not add any.

**clang-tidy** (22.1.3, same folder), **read only**. Never `--fix`,
`--fix-errors` or `clang-apply-replacements`: its fix-its follow a declaration
into every file that uses it, including the Dusklight checkout and the
vendored tree, whatever `HeaderFilterRegex` says. It needs a compile database
from an analysis-only configure (compiles nothing), in a Visual Studio x64
developer prompt:

    python -I tools/sheets.py gen
    cmake -S mod -B build/tidy -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo ^
      -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl ^
      -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL ^
      -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
    clang-tidy -p build/tidy --quiet mod/src/<file>.cc
    clang-tidy --quiet tools/convert_cli/main.cc -- ^
      --driver-mode=cl /std:c++20 /EHsc /utf-8 /Imod/src

(The configure fetches fmt; add `-DFETCHCONTENT_SOURCE_DIR_FMT=<an fmt
checkout>` to configure without the network. `.inc` and `.h` files are
checked through the `.cc` units that include them.) Over all 61 units it
reports today (distinct places):

| Check | Places | Where |
|---|---:|---|
| `clang-diagnostic-exit-time-destructors` | 57 | exception 4, section 5 |
| `clang-diagnostic-global-constructors` | 89 | exception 4: 57 variables with a global constructor, 32 with a global destructor |
| `readability-identifier-naming` | 51 | exception 8: 41 methods, 10 functions |
| `google-runtime-int` | 7 | exception 11 |
| `google-explicit-constructor` | 1 | exception 17 |
| `google-readability-casting` | 0 | |

Every place is one of the exceptions in section 4.1.

**Python** (pyink 26.5.1, pylint 4.1.4, pyrefly 1.5.0; Python 3.11, the
build's 3.11.9):

    pyink --check tools
    pylint --rcfile=tools/pylintrc tools/*.py tools/fmt/*.py
    pyrefly check
    pyrefly check tools/fmt/prep_comments.py tools/fmt/postwrap.py

All four are clean today. (`pyrefly check` alone covers `tools/*.py` only.)

**Blame**: formatting commits are listed in `.git-blame-ignore-revs`; run
`git config blame.ignoreRevsFile .git-blame-ignore-revs` once per clone.

**Behaviour**: style changes must not change the compiled code. The object
code comparison that proved this for every style commit (and the Python
golden-output harness) are proof tools that live outside the repository.

## 4. Exceptions

### 4.1 Rules we do not apply

Counts were measured on the tree this document describes, with the tools
named in section 3, unless they say "research": those were measured once,
before the style work, and not again.

1. **Include order** ("Names and Order of Includes"). Order kept as written;
   clang-format never sorts (`SortIncludes: Never`). `dolphin/types.h` does
   `#define nullptr NULL` under MSVC, so `mod.h` (fmt) must come before
   every game header; Google's order would break 45 of 47 files (research).
   cpplint: 135 findings, filtered.
2. **Long string literals** ("Line Length"). 345 lines are over 80 columns,
   each because of one whole string literal: 67 Hero's Shade dialog lines,
   271 `dev.log` trace and log messages, 7 UI, error and item texts. They
   stay on one line so a message seen in `dev.log` or on screen is found in
   the source with one search (`BreakStringLiterals: false`). The guide
   allows only unsplittable literals at namespace scope, so this is our own
   exception. Every other line is at most 80 columns (`#include` lines
   included).
3. **`.inc` fragments and unity units** ("Self-contained Headers"). 81 `.inc`
   files in scope are textual parts of the unit that includes them (most inside
   `namespace ww`, in `ww_link/player_unit.cc`); 34 must be (research), because
   they define members of the vendored player class (15 do) or share
   unnamed-namespace items, and splitting the rest changes the object code. They
   have no guards and rely on their includer's includes.
   `ww_link/player_unit.cc` and `ww_link/particle_unit.cc` compile 27 vendored
   tww `.cpp` files as one unit (8 and 19). Three generated files are fragments
   too: `ww_link/player_unit/engine/ww_absent.gen.inc`, `ww_enums.gen.inc`,
   `ww_res_tables.gen.inc`.
4. **Static objects that are not trivially destructible** ("Static and Global
   Variables"). 57 (section 5). Dusklight unloads the DLL at quit and whenever
   the mod is disabled; the guide's "never destroyed" form (`*new T`) would leak
   on every disable (one table is about 16 MB). No new ones. Also 57
   namespace-scope variables are set up by code at load time (clang
   `-Wglobal-constructors`): 33 TP `cXyz` values, 13 objects of our own or game
   types, 11 `getenv` reads, lambdas or a clock read. Two depend on order, each
   inside one file (`ww_link/camera/lock_on_camera.cc`: `kStartRead` reads
   `kCamOld` above it; `ww_link/audio/sound.cc`: `g_bank` takes the address of
   `g_wave_bank`).
5. **Exceptions** ("Exceptions"). 69 `throw` (in 10 files of
   `mod/src/wwhd_converter`), 19 `try` / `catch` (`wwhd_converter/convert.cc`,
   `wwhd_converter/item_icons.cc`, `tools/convert_cli/main.cc`): only in
   `mod/src/wwhd_converter` and `tools/convert_cli`, whose error handling is
   built on them. `/EHsc` stays ("Windows Code" allows it for the STL).
6. **RTTI** ("Run-Time Type Information (RTTI)"). 2 `dynamic_cast` in a
   dev-only scan of TP's collision classes (`tp_player_hooks.cc`); no `typeid`.
7. **`<filesystem>`** ("Disallowed standard library features"). 8 files include
   it (`dev_tools/dev_log.cc`, `mod_state.cc`, `wwhd_converter/yaz0_sarc.cc`,
   `wwhd_converter/convert.cc`, `wwhd_converter/item_icons.cc`, `hd_link.cc`,
   `ww_link/resources.cc`, `tools/convert_cli/main.cc`); 7 of them use 57 of its
   names (`std::filesystem::` / `fs::`); `hd_link.cc` includes it and uses none.
   Replacing it rewrites the converter's file handling. No new files.
8. **Names shaped like the foreign API** ("Exceptions to Naming Rules").
   Kept as they are, and hidden from clang-tidy by ignore patterns:
   - compat functions and stand-ins named like TP / WW code (`dComIfGp_*`,
     `mDoAud_*`, `fopAcM_*`; a capital letter before the first underscore),
     WW stand-in types (`daPy_lk_c`, `*_c`, `*_class`, `cXyz`), their decomp
     members (`mFoo`, `mpFoo`, `m6E15`, `unk_40A`, `field_0x6cc`) and lowerCamel
     methods (`setRatio`, the 50 `daPy_lk_c::procZm*`), WW's `isEsa`,
     `isEmono`, `isDaizaItem` and `FLOAT_MAX`;
   - macros that stand in for WW names (`JKRReadIdxResource`,
     `l_at_cps_src`, `CheckCreateHeap`: any macro with a lower-case letter;
     ours are UPPER_CASE);
   - SDK names copied as enumerators and constants: `GX2_FMT_*`, `GX_TF_*`
     (12), `CC_*`, `CA_*` (17), `GX_BL_*` / `GX_LO_*` (13);
   - the WW enumerators of the tww-copied tables (not linted at all);
   - the 3 Dusklight entry points (`mod_initialize`, `mod_update`,
     `mod_shutdown`) and hook symbol strings;
   - the five converter functions `sheets/assets.json` names as text:
     `conv_fmdl_to_bdl`, `conv_fska_to_bck`, `conv_ftex_to_bti`,
     `conv_ftxp_to_btp`, `convert_all` (renaming them would change the
     sheets and the generated header).
   Not hidden (clang-tidy reports them, 51): 41 snake_case methods, which
   the guide allows for accessors and mutators (`size`, `data`, `model`,
   `set_light_type`), and WW stand-in methods (`chk_light`, `start`, `stop`);
   the check cannot tell them apart (the parsers of `hd::bfres::File` and
   `Msbt::get` among them are not accessors: section 4.2). And 10 WW names
   behind our `ww_` prefix (`ww_JKRReadIdxResource`, `ww_dKy_plight_set`,
   `ww_dKy_plight_cut` and seven `ww_enemy_bt_*`): the ignore pattern wants
   a capital letter before the first underscore.
9. **Forward declarations of game classes in our headers** ("Forward
   Declarations"): including the game headers there would change the include
   order (exception 1).
10. **Long functions** ("Write Short Functions"). 314 functions are over 40
    lines, 8 over 400 (clang-tidy `readability-function-size`). The guide sets
    no hard limit; splitting them changes the object code.
11. **Game types and calling style** ("Integer Types", "Inputs and Outputs").
    `u8`, `s16`, `f32` and the other game typedefs, and output parameters by
    pointer, as the foreign API uses them. `long` where a C library call
    returns it (`std::ftell`, `std::strtol`, `std::strtoul`: 7 places).
12. **No licence boilerplate** ("Legal Notice and Author Line"). The project
    has no licence (README); each file starts with a file comment instead.
    cpplint `legal/copyright` is filtered.
13. **Header guard spelling** ("The #define Guard"). Guards are
    `ZELDAMIX_<PATH>_<FILE>_H_` with the path under `mod/src`
    (`ZELDAMIX_WWHD_CONVERTER_BIG_ENDIAN_BYTES_H_`), as the guide asks. cpplint
    cannot add the project prefix, so `build/header_guard` is filtered.
14. **Classes with public data** ("Access Control", "Structs vs. Classes").
    `hd::Writer` (`buf_`, used from outside 40 times), `WwWaveHandle` (`wave_`)
    and `ZmButton` (`link_switch_button.cc`) are classes whose members are all
    public; their data members carry the class member's trailing `_`.
15. **Weak names** ("Choosing Names"). Names were converted by case only, so
    decompiler and Hungarian leftovers stay: 243 of the renamed variable,
    field and member names contain a one-letter word or start with `n_` /
    `p_` / `u_` / `f_` (165 without the axis endings `_x`, `_y`, `_z`, `_w`,
    `_h`, `_u`, `_v`), such as `u_var1`, `p_call_back`, `n_r`, `f_ok`,
    `shown_c`; three non-type template parameters are called `i` / `n`.
    Function names that read badly after the conversion: 29 `ZmHstory*`,
    `TpshieldPutOut`, `ZmCsduelLab`, `ZmPushpullKeep`, `ZmSwchainRelease`,
    `ZmPuppetDkcaughtPlace`, `ZmGcLabEvbits`, `Stagex` (beside `Stage`),
    `Ganondorf` / `Bokoblin` (nouns for functions that fill a parry window)
    and the hand-chosen `DevTraceOn` (it writes a trace line). To be reviewed
    by hand.
16. **Function comments** ("Function Comments"). By a rough count (the first
    word of the comment above each function at namespace scope), 486 of
    1,947 function comments (25%) start with a verb in the guide's "Opens the
    file" form; the others start with a noun phrase ("TP's ...", "The
    lock-on camera's ...", "His ...") or a condition ("After ...", "True when
    ..."); and some prototypes repeat the comment of their definition.
17. **Small token exceptions**, each kept because the compiled code would
    change:
    - one switch without `default:`
      (`ww_link/player_unit/moves/roll_rules.inc:65`, a switch on a WW proc
      number; "Switch Statements");
    - one implicit conversion: `WwBgs::operator ::dBgS&()`
      (`ww_link/player_unit/engine/ww_engine_calls.inc:24`), which vendored code
      relies on ("Implicit Conversions");
    - one post-increment whose value is unused: `mLoopCount++`
      (`ww_link/player_unit/engine/anim_sounds.inc:86`, a WW stand-in member;
      "Preincrement and Predecrement").
    The functional casts of `ww_link/particle_unit.cc` and
    `ww_link/player_unit` that were kept at first are named casts now (their
    own proof and lab run): clang-tidy reports no cast of ours ("Casting").
18. **Warnings** ("Windows Code": level 3, warnings as errors). The build runs
    at the compiler's default level; not decided yet.
19. **Python** ("Line length", "Strings", "Lint", "Power Features"). 20
    `pylint: disable` comments: 15 `line-too-long` (regex literals, rule
    tables and generated C++ lines kept whole), 2 `unspecified-encoding`
    (files read in the locale's encoding, as before), 2
    `broad-exception-caught`, 1 `eval-used` (`ww_exclude.py` evaluates `#if`
    expressions). `%` formatting is kept (allowed); 5 `assert` statements are
    kept because changing them alters error paths; one `# type: ignore`
    (`ww_enums.py`). The tools need Python 3.10 or later (`list[int]` and
    `X | None` in annotations read at import; before the style work they ran
    on 3.8) and are checked with Python 3.11 only.

### 4.2 What the code still does not follow

Measured on this tree: rules the code still breaks, and texts that still
carry old names. Changing any of them is work for a later, separately proven
step; none changes what the game does today.

- **Header declarations the defining unit never sees** ("Names and Order of
  Includes": `foo.cc` includes `foo.h`). 109 declarations: 106 in
  `ww_link/player_unit.h`, which `ww_link/player_unit.cc` does not include, and
  3 in `dev_tools/dev_tools.h`, defined in `dev_tools/stall_watchdog.cc` and
  `dev_tools/keyboard_stick.cc`, which do not include it. Only the linker checks
  that they match their definitions.
- **Hand-written prototypes** ("Include What You Use"): 39 prototypes of our
  functions sit next to their callers: 33 in the player unit
  (`ww_link/player_unit.cc` and
  `ww_link/player_unit/engine/ww_engine_calls.inc`, `moves/grab_and_lift.inc`,
  `ww_items/arrows.inc`, `tp_world/epona_story.inc`: including
  `ww_link/tp_side_modules.h` there re-orders its functions, 57 moved), 2 in
  `mod_state.cc` and 1 in `dev_tools/stall_watchdog.cc` (units without game
  headers: the headers would bring in `dolphin/types.h` and its `nullptr` macro,
  exception 1), 2 in `ww_link/cutscenes/heros_shade_lessons.cc` and 1 in
  `tools/convert_cli/main.cc` (`png.cc` has no header).
- **One header for many files** ("Header Files"): `ww_link/tp_side_modules.h`
  declares what 26 `.cc` files define.
- **`reinterpret_cast` to TP structs** ("Casting"): 10 casts from `fopAc_ac_c*`
  to a TP struct that has no base class today:
  `ww_link/player_unit/tp_world/switch_monkey_chain.inc:32, 82, 195, 201`
  (`obj_sw_class`), `tp_items/fishing_rod.inc:118, 326, 347, 418, 440`
  (`dmg_rod_class`), `tp_items/bottles.inc:620` (`e_sm2_class`). Right while the
  struct only starts with the actor's data; if Dusklight's headers ever derive
  these structs from `fopAc_ac_c`, they should become `static_cast`.
- **Method names** ("Function Names"): `hd::bfres::File`'s parsers `model`,
  `texture`, `skeletal_anim`, `tex_pattern_anim`, `shader_param_anim` and `find`
  kept the accessor spelling, though they parse and throw, while its one-line
  getter `Group` was renamed; `Msbt::get` (`wwhd_converter/item_icons.cc`)
  decodes a message.
- **Weak names** and **noun-phrase comments**: exceptions 15 and 16.
- **Old file names in text**, kept on purpose because they are runtime
  strings or sheet data: the usage string in `tools/convert_cli/main.cc`
  ("see the comment at the top of main.cpp"), `sheets/hooks.json`
  (`hooks.cpp`, `tp_wolf.cpp`, `ww/ww_attention.cpp`, `ww_wolf.inc`,
  `ww_sumo.inc`), `sheets/assets.json` (`ww/ww_attention.cpp`),
  `sheets/enemy_hit_windows.json` (`bridge.cpp`), `sheets/equipment.json`
  (`mod/src/ww/compat/ww_wood.inc`), `sheets/handoffs.json`
  (`ww_goroncatch.inc`, `ww_sumo.inc`, `ww_whistle.inc`, `ww_wolf.inc`),
  `sheets/items.json` (`ww_crod.inc`, `ww_ironball.inc`, `ww_rod.inc`,
  `ww_spinner.inc`), and their copies in the headers of `mod/src/generated/`
  (the four `items.json` names are in the DLL, as `sheet_items.gen.h` is
  compiled into the player unit); `docs/RENAMES.tsv` gives each new name.
  `mod/third_party/tww/README.md` names `mod/src/ww/compat/`: it is part of
  the verbatim vendoring commit that the vendored tree is rebuilt from.
  Old names in sheet text:
  `sheets/handoffs.json` names `kCatchPoses` (now `s_catch_poses`), and the
  hook ids `tp_horse`, `tp_sumo`, `tp_scripted` equal the old names of
  `TpHorse`, `TpSumo`, `TpScripted`.
- **Python version**: no rule of the guide, but stated nowhere before: the
  tools need 3.10 or later and are checked with 3.11 only (exception 19).

### 4.3 cpplint suppressions in the code

With the filters in `CPPLINT.cfg`, cpplint reports 0 findings. These places
carry a `NOLINT` with its reason on (or just above) the line:

| Category | Count | Where and why |
|---|---:|---|
| `build/include_what_you_use` | 6 | the header comes through `mod.h`: `dev_tools/tp_link_material_dump.cc`, `mod.cc`, `ww_link/camera/item_cameras.cc` have no standard-header block to add it to (exception 1); in `ww_link/particle_unit.cc` (2) and `ww_link/tp_world/switch_ball.cc` the include in the top block changes the object (string-literal and linker-directive order) |
| `runtime/int` | 7 | `long` that holds what `std::ftell`, `std::strtol`, `std::strtoul` return (exception 11) |
| `build/c++17` | 8 | the 8 `#include <filesystem>` lines (exception 7) |
| `runtime/string` | 4 | the four global `std::string` in `mod_state.cc` (exception 4) |
| `runtime/printf` | 1 | a bounded `strcpy` in `ww_link/player_unit/tp_items/wooden_shields.inc` (`%15[a-z]` into 16 bytes) |
| `whitespace/braces` | 1 block | `kLines` in `ww_link/cutscenes/heros_shade_text.cc`: clang-format sets its opening brace on a line of its own (exception 2); `NOLINTBEGIN` / `NOLINTEND`, as clang-format moves a trailing comment off that line |

The `kLines` markers are bare (they silence every check in the block; it has
no other finding). Of the four spellings with and without
`(whitespace/braces)` only the bare pair is clean in both tools: clang-tidy
reads `NOLINTBEGIN(whitespace/braces)` with a bare `NOLINTEND` as unmatched,
and cpplint 2.0.2 reports `NOLINTEND(whitespace/braces)` as
`readability/nolint`.

Not reported because `build/include` is off in `mod/src/ww_link`: one duplicate
include in `ww_link/player_unit.cc` (`JSystem/JKernel/JKRExpHeap.h`, again after
`}  // namespace ww`, below the file's `VERSION` macro switches), and
"`ww_link/player_unit.cc` should include its header file" (section 4.2).

### 4.4 cpplint categories turned off, and why

Counts: cpplint with no filters on the committed tree.

| Category | Where | Reason |
|---|---|---|
| `legal/copyright` | all | exception 12 (170) |
| `build/include_order` | all | exception 1 (135) |
| `build/header_guard` | all | exception 13 (56: two per header) |
| `build/include_subdir` | all | false: `mod.h`, `tp_player_hooks.h` and `hd_link.h` sit at the include root, so `#include "mod.h"` is its full path (71) |
| `whitespace/line_length` | all | exception 2; clang-format holds every other line to 80 (345) |
| `whitespace/indent`, `indent_namespace` | all | clang-format owns indentation; cpplint reads continuation lines as indented code (26, all false) |
| `readability/casting` | all | false on function types in hook macros (`DEFINE_HOOK_SYMBOL(..., int(daArrow_c*), ...)`, 27) and on `&static_cast<T*>(p)->m` (2); clang-tidy checks casts |
| `build/include` | `mod/src/ww_link` | the unity units and `.inc` includes (exception 3): cpplint compares the include path from `mod/src` with the path from the repository root (89); also hides the two findings of section 4.3 |
| `build/include_what_you_use` | `mod/src/ww_link/player_unit` | fragments use their includer's includes (exception 3; 62); `ww_link/` turns it back on for the rest |
| `whitespace/blank_line` | `mod/src/ww_link/player_unit` | false: fragments that start by closing `namespace ww` after their file comment (4) |

## 5. Static objects that are not trivially destructible

All 57 (clang `-Wexit-time-destructors`). "local" = function-local `static`.

| File | Variables |
|---|---|
| `dev_tools/pad_script.cc` | `s_ev` (vector) |
| `hd_link.cc` | `g_hd_link` (HdLink: vectors, map, string, unique_ptrs); local `s_done` (vector) |
| `mod_state.cc` | `g_thread` (thread); `g_msg`, `g_error`, `g_cache_dir`, `g_requested_game_dir` (string) |
| `tp_player_hooks.cc` | local `s_list` (vector) |
| `ww_link/audio/sound.cc` | `g_data` (SoundData), `g_handles` (vector), `g_wave_bank`, `g_bank`, `g_sounds` (vector of unique_ptr), `g_update`, `g_install` (UpdateCmd); local `s_unmapped` (vector) |
| `ww_link/audio/tp_link_voices.cc` | two locals `s_seen` (vector) |
| `ww_link/camera/lock_on_arrow.cc` | `g_cur` (holds a TP `mDoExt_bckAnm`) |
| `ww_link/cutscenes/heros_shade_text.cc` | `g_built` (map) |
| `ww_link/moves/link_switch_button.cc` | `g_look` (Look) |
| `ww_link/particle_unit.cc` | `g_particle_packet` (a TP `J3DPacket`); locals `kHiddenIds`, `s_seen` (vectors) |
| `ww_link/player_unit/engine/ww_engine_calls.inc` | locals `s_pla[16]`, `s_pla` (TP `cM3dGPla`) |
| `ww_link/player_unit/lab/deku_leaf_lab.inc` | local `s_last` (string) |
| `ww_link/player_unit/moves/body.inc` | locals `s_table`, `s_torso`, `s_ids`, `s_list` (vectors) |
| `ww_link/player_unit/moves/clothes.inc` | `s_green_tunic` (vector) |
| `ww_link/player_unit/moves/ending_blow.inc` | `s_spin_sph` (TP `dCcD_Sph`) |
| `ww_link/player_unit/moves/link_switch.inc` | local `s_at` (vector), local `s_last` (string), `g_pv` (Preview) |
| `ww_link/player_unit/tp_items/iron_boots_magnets.inc` | `s_zm_magne_poly`, `s_zm_fly_poly` (TP `cBgS_PolyInfo`) |
| `ww_link/player_unit/tp_world/cannons.inc` | local `s_last` (string) |
| `ww_link/player_unit/tp_world/epona.inc` | `s_hs_start_angle` (TP `csXyz`), `s_hs_blur` (`daBoomerang_blur_c`) |
| `ww_link/player_unit/tp_world/switch_turn.inc` | local `kFoes` (vector) |
| `ww_link/player_unit/ww_items/grappling_hook.inc` | three locals `s_lin` (TP `dBgS_ObjLinChk`) |
| `ww_link/player_unit/ww_items/hookshot_chain.inc` | `g_held_chain` (ZmHeldChain, a TP `J3DPacket`) |
| `ww_link/resources.cc` | `g_link`, `g_bti` (maps), `g_files` (vector), `g_anim_thread` (thread), `g_anim_files` (unordered_map, about 16 MB) |
| `ww_link/tp_world/epona_story.cc` | local `s_path` (vector) |
| `ww_link/tp_world/switch_ball.cc` | local `s_last` (string) |
| `ww_link/ww_items/heros_charm.cc` | `g_seen` (unordered_map) |
| `ww_link/ww_items/item_ring.cc` | locals `s_cache` (vector), `s_text[kRingCount]` (string) |

## 6. Rules for new code

- Run `bash tools/fmt/fmt.sh`; `fmtcheck.sh`, cpplint and the Python checks
  must stay as clean as they are (section 3).
- Names: types and functions `CamelCase`; variables, parameters and struct
  fields `lower_case`; class data members `lower_case_`; namespace-scope and
  static variables `g_` / `s_` + `lower_case`; constants with static storage
  `kCamelCase`; enumerators `kCamelCase`; macros `ZM_UPPER_CASE`. Foreign-
  shaped names only where we stand in for a TP / WW name.
- Headers: a real header is `.h` with a `ZELDAMIX_<PATH>_<FILE>_H_` guard;
  a file meant to be included in the middle of another is `.inc`.
- Declare our functions in a header, never by a prototype next to the caller.
- `mod.h` first, then the game headers; never sort includes.
- No new static objects with destructors, no new `<filesystem>` users, no
  exceptions outside `mod/src/wwhd_converter` and `tools/convert_cli`, no
  `dynamic_cast`.
- Casts: `static_cast` and friends, never `T(x)` or `(T)x` for built-in
  types.
- `override` and `nullptr` are macros under this build (`dolphin/types.h`
  defines them away while MSVC reports `__cplusplus` as 199711L), so the
  compiler checks neither: get them right by reading.
- Comments: a file comment at the top of every file; a comment above every
  function declaration, starting with a verb ("Opens the file"); a comment
  for every global.
- Python: Python 3.11, type annotations on every function, docstrings,
  `main()` behind `if __name__ == "__main__":`, `with` for every `open()`.
- Never let a fixing tool write outside this repository (clang-tidy fix-its,
  replacement tools): the Dusklight and tww checkouts are shared.
