# ZeldaMix MODLOG

Journal for the Wind Waker Link → Twilight Princess (Dusklight) crossover. Architecture, versions, formats,
and milestones.

## Setup (2026-10-11)
- Workspace layout: `dusklight/` (host, v2.0.3, commit `34a144a493`), `tww/` (`zeldaret/tww`,
  `342d447b`), `wwhd-recomp/` (reference only, never linked or copied), `zeldamix/` (this repo).
- Game dumps (user-supplied, never committed): Twilight Princess (USA) GameCube `.rvz`; Wind Waker HD USA v0
  (title `0005000010143500`, version 0) extracted (`code/`, `content/`, `meta/`).
- Toolchain: VS 2026 Build Tools 18.10.2 (MSVC, `clang-cl`, Win11 SDK 26100, CMake, Ninja), Python 3.12.10,
  Vulkan SDK 1.4.363.0, ffmpeg.
- Dusklight built with preset `windows-msvc-relwithdebinfo`; runs the TP USA dump (D3D12).
- WWHD reference build used only for side-by-side format/behavior verification (`--game <dump> --save <dir>`).

## Route
- Implemented as a Dusklight native C++ mod (Dusklight 2.0 mod API: function hooks, actors, overlays, config,
  Mods menu panel). No host fork changes required.
- WW Link's code: `zeldaret/tww` `daPy_lk_c` compiled into the mod inside `namespace ww`, against Dusklight's TP
  headers plus a compat layer (`mod/src/ww/compat/`). TP's `daAlink_c` stays the registered player so every TP
  actor that talks to Link keeps working; while WW Link is active, `daAlink_c::execute/draw` are replaced by
  the `ww` body's and the result is synced onto `daAlink_c`.
- WW HD assets: `Link.bfres` / `LkAnm.bfres` / `Always.bfres` (Wii U FRES 3.4) inside
  `content/Common/Pack/permanent_3d.pack` (SARC → Yaz0 SARC), plus `permanent_2d_*.pack`, `Particle.szs`,
  `ProgramTexture.szs`, and `content/Cafe/US/AudioRes/JAudioRes`. Converted on first launch into J3D
  (BMD/BCK/BTP/BTK/BRK/BPK/BTI), JPC particles, and JAudio banks in the mod's data folder (`wwhd_link/`),
  loaded by TP's own J3D/JAudio loaders.

## Facts
- `Link.bfres`: 54 FMDL (same names as GC `Link.arc` BDLs: `cl`, `katsura`, `hands`, `swa`, `sha`, `swms`,
  `shms`, `bow`, ...), 112 FTEX (GX2 `0x431` BC1-sRGB, `0x433` BC3-sRGB, `0x034` BC4, `0x035` BC5), 7 FSKA,
  16 FTXP.
- `cl` skeleton: 42 bones, names identical to GC `cl.bdl` (`link_root`, `center`, `body_chn`, ..., `cl_back`);
  rotations stored as Euler XYZ radians (FSKL flags `0x1200`). Vertex attrs float32 (`p0`/`n0` xyz, `c0` rgba,
  `u0` xy), skin indices u32 (`i0`), weights float (`w0`).
- `LkAnm.bfres`: 322 FSKA named as lowercase GC BCK names (`tww` `assets/GZLE01/res/Object/LkAnm.h` has the
  index enum), 130 FTXP, 155 FVIS.
- WW HIO tuning is in `tww` `src/d/actor/d_a_player_HIO_data.inc` (e.g. run `17.0` = `mMove.field_0x18`).
- Both games: 1 unit = 1 cm, Y up, `s16` angles, 30 Hz logic. WW Link wall checks 30.1/89.9/125, TP 30/130/~150.

## Code Freeze Summary — `2feea88`

- **Final Freeze SHA:** `2feea88` (681 commits on `main`, converter version `kConverterVersion = 91`; prior pre-D113 freeze `e338326`).
- **Core WW Link & HD Asset Pipeline:** SARC/Yaz0/BFRES/BFLIM/GX2-untile/BCn converter (`mod/src/hd/`),
  vendored `zeldaret/tww` `daPy_lk_c` and JParticle engine (`mod/ww/tww/`), compat layer (`mod/src/ww/compat/`),
  and first-launch background conversion with manifest/pack-aware caching.
- **Lighting, Shaders & Expressions:** Toon-shaded HD body and equipment driven by TP's scene lights, room
  lights, lantern, and ambient (`LIGHT` / `LIGHT2` / `G_LIGHT2A`); eye whites lit as skin; bottle liquid and
  ice-arrow ambient; full eye/brow/mouth face expressions across gameplay, TP cutscenes, and sumo (`R24` / `R27`).
- **Combat, Parry, Shields & Hidden Skills:** Wind Waker parry against TP enemies (`PARRY`) and in the
  Ganondorf sword duel (`PARRYGND`), TP Ordon and Wooden Shields on WW Link with TP burn rules and guard sounds
  (`SHIELD`), Master Sword hit-type propagation (`AT_TYPE_MASTER_SWORD`), blocked-blow WW clang marks, Hero's
  Shade lessons 2–7 (`SHADE`), and WW Link's own death animations (`R21`).
- **Items, Magic, Ring & Optional Packs:** Wind Waker item ring with WWHD icons and MSBT item text (Deku Leaf,
  Skull Hammer, Fire/Ice/Light Arrows, Telescope, Grappling Hook, Hero's Charm with WWHD boss HP bar), WW magic
  meter and magic jars, full TP item/gear parity (`ITEMGAPS`, `HOOKACTOR`, `G_REFINE_ACTIONS` — Clawshot
  including underwater and actor/boss hanging, Ball and Chain, Spinner, Dominion Rod, Slingshot, Lantern,
  Iron Boots, empty bottle swings), and optional external packs for Zora Armor, Magic Armor, and sumo.
- **Epona, Camera & Audio:** Epona riding, goat herding, Bulblin chase/jousts, wagon escort, rodeo, boar ride,
  and Ganondorf chase poses (`EPONA2`); Wind Waker Z-target arrow and tuned lock-on camera (`CAMERA`); JAudio
  playback for WW Link voices, SFX, battle music, and fanfares.
- **Bosses, Minibosses & Final Polish (`BOSSES` → `FOLLOW2` `91be419` → `ENDFIX` `e338326`):**
  - All eight minibosses (`MINI`) and all dungeon/endgame bosses (Diababa, Fyrus, Morpheel, Stallord,
    Blizzeta, Armogohma, Argorok, Zant, Puppet Zelda, Beast Ganon up to the stage where TP is wolf only,
    and Ganondorf) won as WW Link, verified, and tuned.
  - `FOLLOW2` (`91be419`): quicksand drowning poses, bomb put-down height/reach, spin-attack sphere hit marks,
    and Ball and Chain front blocking without shield.
  - `ENDFIX` (`e338326`): Midna hints kept off `A` (Z only), TP electric shock damage and exit/death handling
    (Temple of Time gate, Bari), Zora Armor bed-height enforcement in TP swim volumes, Collection preview on
    Epona standing with shield on arm, and dev-trace per-frame proc deduplication.
  - **D113 (`feat/fall-damage-c`, `2feea88`):** TP fall damage (`-4` at `>=2000`, `-8` at `>=6000`), `3000`-unit
    roll-cancel, and jump-cut landing parity.

## Style Refactor — Google C++ / Python style guides, from `c184c1b`

- **Scope:** our C++ (`mod/src`, `tools/convert_cli`: 170 files) and Python (`tools/*.py`, `tools/fmt/`) brought to
  the Google style guides as fetched on 2026-11-25, starting from main at `c184c1b`, on a branch merged phase by
  phase (`--no-ff`). Not touched: the vendored tree `mod/ww/tww` (only the port tools write there), generated files
  (their generators changed), the four tables copied from tww, `sheets/*.json`. Rules, exceptions with their
  reasons, how to check a change, and what the code still does not follow: `docs/STYLE.md`.
- **Behaviour unchanged.** Every commit was compared as object code with the commit before it (a proof tool outside
  the repository: objects per section and relocation, normalised DLL, `.dusk` package, link order, warnings;
  generators re-run with no diff; Python tools against golden outputs). Formatting, Python, token, header-guard,
  comment and lint commits compile to identical objects. Braces, module headers, the renames, the named casts in
  `ww/compat` and `ww/particle_tu`, and the file rename compile to the same instructions and data with moved
  addresses (layout only, static-initialiser and hook order unchanged); each of those merges also passed the lab
  regression suite against a control build in the same session. `kConverterVersion` stays 92: converted assets stay
  valid.
- **Formatting:** clang-format 22.1.3 on a Google base (`.clang-format`): 80 columns, 2-space indent, braces on
  every controlled statement, includes never sorted (`mod.h` must come first). Whole string literals stay on one
  line (345 lines). Formatting commits are in `.git-blame-ignore-revs`; `tools/fmt/fmt.sh` / `fmtcheck.sh`.
- **Tokens and casts:** `nullptr`, `255.0f` float literals, `++i`, `override` / `explicit` / `default:`, namespace
  closing comments, no using-directives; `f32(x)` and C-style casts became `static_cast` / `reinterpret_cast`.
- **Headers:** `#define` guards `ZELDAMIX_<PATH>_<FILE>_H_` instead of `#pragma once`; the 13 fragment headers
  became `.inc` (`ww_engine.hpp` -> `ww_engine.inc`, `ww_himo2.hpp` -> `ww_himo2_pre.inc`); module headers
  (`dev.h`, `hooks.h`, `ww/bridge.h`, `ww/player_tu.h`, `ww/tp_hooks.h`, ...) replace hand-written prototypes.
- **Names** (`docs/RENAMES.tsv`, old -> new, checked against both trees): functions and methods PascalCase
  (`ww_body_create` -> `WwBodyCreate`, `dump_tp_link_materials` -> `DumpTpLinkMaterials`); namespace-scope and
  static variables `g_` / `s_` + snake_case (`g_hdLink` -> `g_hd_link`, `s_greenTunic` -> `s_green_tunic`);
  constants `kName` (`ZM_TP_AT_GRP_ALL` -> `kZmTpAtGrpAll`); types (`dBgS_ww` -> `WwBgs`); enumerators (`BrowMask`
  -> `kBrowMask`); class members `name_` (`m_data` -> `data_`); struct fields, locals and parameters snake_case
  (`texH` -> `tex_h`). Our names that the port rules write into the vendored tree changed with the rules
  (`zm_grab_stts` -> `ZmGrabStts`). Kept: names shaped like the TP / WW / SDK API, `ZM_DEV_*` switches, tuning-file
  lines and every runtime string, the five converter functions `sheets/assets.json` names.
- **Files:** `.cpp` / `.hpp` -> `.cc` / `.h`; generated `.gen.hpp` -> `.gen.h`, or `.gen.inc` for the three
  generated fragments. Comments and docs name the new files; runtime strings and sheet text keep the old ones.
- **Folders and files renamed for meaning** (2026-11-26, after the user found the old names said nothing): the
  folders say what they hold and the files what they do (README "Source layout"; `docs/RENAMES.tsv` has one row per
  file). For example `ww/compat/ww_engine.inc` -> `ww_link/player_unit/engine/ww_engine_calls.inc`,
  `ww/tp_collect.cc` -> `ww_link/link_switch_button.cc`, `hd/archive.cc` -> `wwhd_converter/yaz0_sarc.cc`,
  `hooks.cc` -> `tp_player_hooks.cc`, `mod/ww/tww/` -> `mod/third_party/tww/` (also `gen/` -> `generated/`,
  `dev.h` -> `dev_tools/dev_tools.h`, `ww/player_tu.cc` -> `ww_link/player_unit.cc`). The CMake source lists are
  now written out in link order (a sorted glob would have re-ordered static initialisers; a configure-time check
  stops with the file name when list and folder disagree); #include strings name
  each file from `mod/src`; guards, generators, port tools and lint settings follow the paths. Same proofs as the
  file rename: the moved `.cc` files compile to the same code and data; only the player unit's `.bss` variables
  sit in another order (289 of them), and the unnamed-namespace hash in 11 RTTI type names follows the path;
  every other commit gives identical objects. Older entries of this log keep the names of their time.
- **Comments:** a file comment on every file; comments added on functions and globals that had none.
- **Python:** pyink 26.5.1, pylint 4.1.4 (`tools/pylintrc`, Google's rc), pyrefly 1.5.0 (`pyproject.toml`); type
  annotations, docstrings, `main()`, `with` for files. The tools now need Python 3.10 or later (checked with 3.11).
- **Lint settings in the repo:** `.clang-format`, `.clang-format-ignore`, `CPPLINT.cfg` (plus four in `mod/`,
  `mod/src/`, `mod/src/ww/`, `mod/src/ww/compat/`), a read-only `.clang-tidy` (never `--fix`: its fix-its write into
  the shared Dusklight checkout), `pyproject.toml`, `tools/pylintrc`, `tools/fmt/`. cpplint, pylint and pyrefly
  report 0 findings.
