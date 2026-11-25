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
| `mod/src/**` (`.cpp`, `.hpp`, `.inc`) and `tools/convert_cli/*.cpp` | our C++: formatted and linted (160 files) |
| `tools/*.py`, `tools/fmt/*.py` | our Python: formatted and linted |
| `mod/src/gen/*`, `*.gen.hpp` | generated: change the generator in `tools/`, never the output |
| `mod/ww/tww/**` | vendored zeldaret/tww: keeps its own style; only the port tools (`tools/ww_*.py`) write there |
| `mod/src/ww/compat/excluded/**` | tww's player parts the build leaves out, kept for reference |
| `mod/src/ww/compat/ww_event_flags.inc`, `ww_particle_name.inc`, `ww_particle_name_tables.inc`, `ww_jgeometry.hpp` | copied from tww (CC0) as data tables: tww's layout and tww's names. Their file names follow our rules and `ww_jgeometry.hpp` has a guard |
| `sheets/*.json` | data |

`tools/fmt/scope.sh`, `.clang-format-ignore`, `CPPLINT.cfg` (with the ones in
`mod/`, `mod/src/`, `mod/src/ww/`, `mod/src/ww/compat/`) and `.clang-tidy` all
draw this line; keep them in step.

## 3. How to check a change

Run from the repository root (Git Bash). Lint the committed content (a fresh
checkout): a work tree with CRLF endings gives false whitespace findings.

**Format** (clang-format 22.1.3, from the Visual Studio 2026 Build Tools'
`VC\Tools\Llvm\x64\bin`; another binary: set `CLANG_FORMAT`). An older
clang-format refuses `.clang-format`.

    bash tools/fmt/fmt.sh         # formats our C++ in place
    bash tools/fmt/fmtcheck.sh    # changes nothing; expect "fmtcheck: clean (160 files)"

`fmt.sh` is more than clang-format: before it, `prep_comments.py` moves
trailing comments that do not fit in 80 columns above their line; after it,
`postwrap.py` wraps the list and table comment lines clang-format leaves
alone. Both change comments only.

**cpplint** (2.0.2, `pip install cpplint==2.0.2`):

    cpplint --recursive --quiet --extensions=cc,h,cpp,hpp,inc mod tools/convert_cli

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
      -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
    clang-tidy -p build/tidy --quiet mod/src/<file>.cpp
    clang-tidy --quiet tools/convert_cli/main.cpp -- --driver-mode=cl /std:c++20 /EHsc /utf-8 /Imod/src

(`.inc` and `.hpp` files are checked through the `.cpp` units that include
them.) Over all 61 units it reports today (distinct places): naming 3,086,
casts 1,714, dynamic initialisers of globals 89, static objects with
destructors 57, `long` 26, implicit conversion 1. Almost all of it is work
that has not merged yet (section 4.2).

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

Counts were measured on the tree this document was written for, unless they
say otherwise.

1. **Include order** ("Names and Order of Includes"). Order kept as written;
   clang-format never sorts (`SortIncludes: Never`). `dolphin/types.h` does
   `#define nullptr NULL` under MSVC, so `mod.hpp` (fmt) must come before
   every game header; Google's order would break 45 of 47 files. cpplint:
   120 findings, filtered.
2. **Long string literals** ("Line Length"). 345 lines are over 80 columns,
   each because of one whole string literal: 263 `dev.log` trace messages,
   67 Hero's Shade dialog lines, about 15 UI and error texts. They stay on one
   line so a message seen in `dev.log` or on screen is found in the source
   with one search (`BreakStringLiterals: false`). The guide allows only
   unsplittable literals at namespace scope, so this is our own exception.
   Every other line is at most 80 columns (`#include` lines included).
3. **`.inc` fragments and unity units** ("Self-contained Headers").
   81 `.inc` files in scope are textual parts of the unit that includes them
   (most inside `namespace ww`, in `ww/player_tu.cpp`); 34 must be, because
   they define members of the vendored player class or share unnamed-
   namespace items, and splitting the rest changes the object code. They have
   no guards and rely on their includer's includes. `ww/player_tu.cpp` and
   `ww/particle_tu.cpp` compile 27 vendored tww `.cpp` files as one unit.
   Three generated headers are fragments too (`ww_absent.gen.hpp`,
   `ww_enums.gen.hpp`, `ww_res_tables.gen.hpp`).
   *If the file-rename phase merges, these three become `.gen.inc`.*
4. **Static objects that are not trivially destructible** ("Static and
   Global Variables"). 57 (section 5). Dusklight unloads the DLL at quit and
   whenever the mod is disabled; the guide's "never destroyed" form
   (`*new T`) would leak on every disable (one table is about 16 MB). No new
   ones. Also 89 dynamic initialisers of namespace-scope variables (mostly
   game-type default constructors and `getenv` reads). Two depend on order,
   each inside one file (`ww/ww_lockon_camera.cpp`: a reader below the value
   it reads; `ww/sound.cpp`: `g_bank` takes the address of `g_waveBank`).
5. **Exceptions** ("Exceptions"). 69 `throw`, 19 `try` / `catch`, only in
   `mod/src/hd` and `tools/convert_cli`, whose error handling is built on them.
   `/EHsc` stays ("Windows Code" allows it for the STL).
6. **RTTI** ("Run-Time Type Information"). 2 `dynamic_cast` in a dev-only
   scan of TP's collision classes (`hooks.cpp`).
7. **`<filesystem>`** ("Disallowed standard library features"). 60 uses in
   8 files (`devlog.cpp`, `state.cpp`, `hd/archive.cpp`, `hd/convert.cpp`,
   `hd/item_icons.cpp`, `link/hd_link.cpp`, `ww/resources.cpp`,
   `tools/convert_cli/main.cpp`); replacing it rewrites the converter's file
   handling. No new files.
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
   - SDK names copied as enumerators and constants: `GX2_FMT_*`, `GX_TF_*`,
     `CC_*`, `CA_*` (29), `GX_BL_*` / `GX_LO_*` (13);
   - the WW enumerators of the tww-copied tables (not linted at all);
   - the 3 Dusklight entry points (`mod_initialize`, `mod_update`,
     `mod_shutdown`) and hook symbol strings;
   - the five converter functions `sheets/assets.json` names as text:
     `conv_fmdl_to_bdl`, `conv_fska_to_bck`, `conv_ftex_to_bti`,
     `conv_ftxp_to_btp`, `convert_all` (renaming them would change the
     sheets and the generated header).
   Not hidden (clang-tidy reports them): 34 methods that are accessors or
   mutators, which the guide lets be snake_case (`size`, `data`, `model`,
   `set_light_type`), or WW stand-in methods (`chk_light`, `start`, `stop`);
   the check cannot tell them apart.
9. **Forward declarations of game classes in our headers** ("Forward
   Declarations"): including the game headers there would change the include
   order (exception 1).
10. **Long functions** ("Write Short Functions"). 305 functions are over 40
    lines, 7 over 400 (clang-tidy `readability-function-size`). The guide sets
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
    (`ZELDAMIX_HD_BYTES_H_`), as the guide asks. cpplint cannot add the
    project prefix, so `build/header_guard` is filtered.
14. **Classes with public data** ("Access Control", "Structs vs. Classes").
    `hd::Writer` (`buf_`, used from outside 41 times), `WwWaveHandle`
    (`wave_`) and `ZmButton` (`tp_collect.cpp`) are classes whose members are
    all public; their data members carry the class member's trailing `_`.
15. **Weak names** ("Choosing Names"). Names were converted by case only, so
    decompiler and Hungarian leftovers stay: about 200 names contain a one-
    letter word or start with `n_` / `p_` / `u_` / `f_` (`u_var1`,
    `p_call_back`, `n_r`, `f_ok`, `shown_c`), and three non-type template
    parameters are called `i` / `n`. To be reviewed by hand.
16. **Function comments** ("Function Comments"). About 46% of function
    comments are noun phrases ("The lock-on camera's ...") rather than the
    guide's "Opens the file" form; and some prototypes repeat the comment of
    their definition.
17. **Small token exceptions**, each kept because the compiled code would
    change:
    - one switch without `default:` (`ww/compat/ww_tproll.inc:65`, a switch on
      a WW proc number; "Switch Statements");
    - one implicit conversion: `dBgS_ww::operator ::dBgS&()`
      (`ww/compat/ww_engine.inc:24`), which vendored code relies on
      ("Implicit Conversions");
    - one post-increment whose value is unused: `mLoopCount++`
      (`ww/compat/ww_anime_sound.inc:105`, a WW stand-in member;
      "Preincrement and Predecrement");
    - 7 functional casts in `ww/particle_tu.cpp` (lines 154, 230, 231, 253,
      254: `u16(x)`, `u32(x)`, `size_t(x)`); re-spelling them moves the
      object's constants ("Casting").
18. **Warnings** ("Windows Code": level 3, warnings as errors). The build runs
    at the compiler's default level; not decided yet.
19. **Python** ("Line length", "Strings", "Lint", "Power Features"). 19
    `pylint: disable` comments: 14 `line-too-long` (regex literals, rule
    tables and generated C++ lines kept whole), 2 `unspecified-encoding`
    (files read in the locale's encoding, as before), 2
    `broad-exception-caught`, 1 `eval-used` (`ww_exclude.py` evaluates `#if`
    expressions). `%` formatting is kept (allowed); 5 `assert` statements are
    kept because changing them alters error paths; one `# type: ignore`
    (`ww_enums.py`). The tools are checked with Python 3.11 only.

### 4.2 Work that has not merged yet

These are style rules the code does not follow yet, because each needs its
own proof. Each line says what changes when that step merges.

- **Casts in `mod/src/ww/compat`** ("Casting"): 1,705 places (clang-tidy),
  `f32(x)` style and C-style. *When it merges: 0 outside the exceptions.*
- **Names of functions, statics, constants, types and enumerators**
  ("Naming"): clang-tidy reports 1,894 function, 100 method, 835 static
  variable, 214 constant and 43 enumerator names; locals, parameters, struct
  fields and class members are already done. Also 274 of our names inside
  the vendored tree (written there by the port rules). *When it merges:
  functions `WwBodyCreate`, statics `g_` / `s_` + `lower_case`, constants
  `kName`; only exception 8 and 15 remain.*
- **Hand-written prototypes** ("Include What You Use"): about 263 prototypes
  of our functions are written next to their callers instead of in a
  header. *When the module headers merge: they move into headers.*
- **`.cc` / `.h` file names** ("File Names"): files are `.cpp` / `.hpp`.
  *When the file rename merges: `.cc` / `.h`, and the guard spellings are
  already right.*

### 4.3 cpplint suppressions in the code

With the filters in `CPPLINT.cfg`, cpplint reports 0 findings. These places
carry a `NOLINT` with its reason on (or just above) the line:

| Category | Count | Where and why |
|---|---:|---|
| `build/include_what_you_use` | 6 | the header comes through `mod.hpp`: `debug_dump.cpp`, `mod.cpp`, `ww/tp_camera.cpp` have no standard-header block to add it to (exception 1); in `ww/particle_tu.cpp` (2) and `ww/tp_sw_ball.cpp` the include in the top block changes the object (string-literal and linker-directive order) |
| `runtime/int` | 7 | `long` that holds what `std::ftell`, `std::strtol`, `std::strtoul` return (exception 11) |
| `build/c++17` | 8 | the 8 `#include <filesystem>` lines (exception 7) |
| `runtime/string` | 4 | the four global `std::string` in `state.cpp` (exception 4) |
| `runtime/printf` | 1 | a bounded `strcpy` in `ww/compat/ww_tpshield.inc` (`%15[a-z]` into 16 bytes) |
| `whitespace/braces` | 1 block | `kLines` in `ww/tp_shade_text.cpp`: clang-format sets its opening brace on a line of its own (exception 2); `NOLINTBEGIN` / `NOLINTEND`, as clang-format moves a trailing comment off that line |

Not reported because `build/include` is off in `mod/src/ww`: one duplicate
include in `ww/player_tu.cpp` (`JSystem/JKernel/JKRExpHeap.h`, again after
`}  // namespace ww`, below the file's `VERSION` macro switches).

### 4.4 cpplint categories turned off, and why

| Category | Where | Reason |
|---|---|---|
| `legal/copyright` | all | exception 12 |
| `build/include_order` | all | exception 1 |
| `build/header_guard` | all | exception 13 |
| `build/include_subdir` | all | false: `mod.hpp` sits at the include root, so `#include "mod.hpp"` is its full path (48) |
| `whitespace/line_length` | all | exception 2; clang-format holds every other line to 80 |
| `whitespace/indent`, `indent_namespace` | all | clang-format owns indentation; cpplint reads continuation lines as indented code (25, all false) |
| `readability/casting` | all | false on function types in hook macros (`DEFINE_HOOK_SYMBOL(..., int(daArrow_c*), ...)`, 27) and on `&static_cast<T*>(p)->m` (2); clang-tidy checks casts |
| `build/include` | `mod/src/ww` | the unity units and `.inc` includes (exception 3): cpplint compares the include path from `mod/src` with the path from the repository root (113) |
| `build/include_what_you_use` | `mod/src/ww/compat` | fragments use their includer's includes (exception 3; 63) |
| `whitespace/blank_line` | `mod/src/ww/compat` | false: fragments that start by closing `namespace ww` after their file comment (5) |

## 5. Static objects that are not trivially destructible

All 57 (clang `-Wexit-time-destructors`; the DLL holds the same 57 atexit
destructors). "local" = function-local `static`.

| File | Variables |
|---|---|
| `devpad.cpp` | `s_ev` (vector) |
| `hooks.cpp` | local `s_list` (vector) |
| `link/hd_link.cpp` | `g_hdLink` (HdLink: vectors, map, string, unique_ptrs); local `s_done` (vector) |
| `state.cpp` | `g_thread` (thread); `g_msg`, `g_error`, `g_cacheDir`, `g_requestedGameDir` (string) |
| `ww/compat/ww_body.inc` | locals `s_table`, `s_torso`, `s_ids`, `s_list` (vectors) |
| `ww/compat/ww_cannon.inc` | local `s_last` (string) |
| `ww/compat/ww_clothes.inc` | `s_greenTunic` (vector) |
| `ww/compat/ww_dekuleaf.inc` | local `s_last` (string) |
| `ww/compat/ww_engine.inc` | locals `s_pla[16]`, `s_pla` (TP `cM3dGPla`) |
| `ww/compat/ww_himo2.inc` | three locals `s_lin` (TP `dBgS_ObjLinChk`) |
| `ww/compat/ww_hookshot.inc` | `g_heldChain` (ZmHeldChain, a TP `J3DPacket`) |
| `ww/compat/ww_horse.inc` | `s_hsStartAngle` (TP `csXyz`), `s_hsBlur` (`daBoomerang_blur_c`) |
| `ww/compat/ww_linkswitch.inc` | local `s_at` (vector), local `s_last` (string), `g_pv` (Preview) |
| `ww/compat/ww_magne.inc` | `s_zmMagnePoly`, `s_zmFlyPoly` (TP `cBgS_PolyInfo`) |
| `ww/compat/ww_sw_turn.inc` | local `s_foes` (vector) |
| `ww/compat/ww_swordskill.inc` | `s_spinSph` (TP `dCcD_Sph`) |
| `ww/particle_tu.cpp` | `g_particlePacket` (a TP `J3DPacket`); locals `s_off`, `s_seen` (vectors) |
| `ww/resources.cpp` | `g_link`, `g_bti` (maps), `g_files` (vector), `g_animThread` (thread), `g_animFiles` (unordered_map, about 16 MB) |
| `ww/sound.cpp` | `g_data` (SoundData), `g_handles` (vector), `g_waveBank`, `g_bank`, `g_sounds` (vector of unique_ptr), `g_update`, `g_install` (UpdateCmd); local `s_unmapped` (vector) |
| `ww/tp_charm.cpp` | `g_seen` (unordered_map) |
| `ww/tp_collect.cpp` | `g_look` (Look) |
| `ww/tp_horse_story.cpp` | local `s_path` (vector) |
| `ww/tp_ring.cpp` | locals `s_cache` (vector), `s_text[kRingCount]` (string) |
| `ww/tp_shade_text.cpp` | `g_built` (map) |
| `ww/tp_sw_ball.cpp` | local `s_last` (string) |
| `ww/tp_voices.cpp` | two locals `s_seen` (vector) |
| `ww/ww_attention.cpp` | `g_cur` (holds a TP `mDoExt_bckAnm`) |

*When the static renames merge, these names change to `lower_case` after
the prefix (`g_hd_link`, `s_green_tunic`); the list stays the same.*

## 6. Rules for new code

- Run `bash tools/fmt/fmt.sh`; `fmtcheck.sh`, cpplint and the Python checks
  must stay as clean as they are (section 3).
- Names: types and functions `CamelCase`; variables, parameters and struct
  fields `lower_case`; class data members `lower_case_`; namespace-scope and
  static variables `g_` / `s_` + `lower_case`; constants with static storage
  `kCamelCase`; enumerators `kCamelCase`; macros `ZM_UPPER_CASE`. Foreign-
  shaped names only where we stand in for a TP / WW name.
- Headers: a real header is `.hpp` with a `ZELDAMIX_<PATH>_<FILE>_H_` guard;
  a file meant to be included in the middle of another is `.inc`.
- Declare our functions in a header, never by a prototype next to the caller.
- `mod.hpp` first, then the game headers; never sort includes.
- No new static objects with destructors, no new `<filesystem>` users, no
  exceptions outside `mod/src/hd` and `tools/convert_cli`, no `dynamic_cast`.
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
