# ZeldaMix MODLOG

Journal for the Wind Waker Link → Twilight Princess (Dusklight) crossover. Paths, versions, formats,
what failed and why, next step.

## Setup (2026-10-11)
- Workspace: `C:\Claude\Recomps\ZeldaMix` — `dusklight/` (host, v2.0.3, commit 34a144a493), `tww/` (zeldaret/tww,
  342d447b), `wwhd-recomp/` (reference only, never linked or copied), `universal-modder/`, `zeldamix/` (this repo).
- Player's dumps: TP USA `D:\Roms\Legend of Zelda, The - Twilight Princess (USA) rvz\...rvz`; WWHD USA v0
  (title 0005000010143500, version 0) extracted at `D:\Roms\The Legend of Zelda - The Wind Waker HD`.
- Installed: VS 2026 Build Tools 18.10.2 (MSVC, clang-cl, Win11 SDK 26100, CMake, Ninja), Python 3.12.10
  (user), Vulkan SDK 1.4.363.0, ffmpeg (universal-modder `um win setup`). Venv for um: `.umvenv`.
- Dusklight built with `scripts/build-dusklight.cmd` (preset windows-msvc-relwithdebinfo); runs the TP USA rvz
  (title screen, D3D12). Data folder `%APPDATA%\TwilitRealm\Dusklight` (fresh; no player saves existed).
- WWHD recomp built from source (`scripts/build-wwhd-ref.cmd`, target `wwhd` only; the `area_sample_test`
  helper fails on M_PI under clang/MSVC ABI, not needed) and runs to the title screen with
  `--game <dump> --save _ref/save`.

## Route
- Merge, as a Dusklight native mod (Dusklight 2.0 has a C++ mod API: function hooks, actors, overlays,
  config). No fork changes needed so far.
- WW Link's code: zeldaret/tww `daPy_lk_c` compiled into the mod inside `namespace ww`, against Dusklight's TP
  headers plus a compat layer (`mod/src/ww/compat`). TP's `daAlink_c` stays the registered player so every TP
  actor that talks to Link keeps working; while WW Link is active, `daAlink_c::execute/draw` are replaced by
  the ww body's and the result is synced onto `daAlink_c`.
- WW HD assets: Link.bfres / LkAnm.bfres (Wii U FRES 3.4) inside `content/Common/Pack/permanent_3d.pack`
  (SARC → Yaz0 SARC). Converted on first launch into J3D (BDL/BCK/BTP) in the mod's data folder, loaded by
  TP's own J3D loaders.

## Facts
- Link.bfres: 54 FMDL (same names as GC Link.arc BDLs: cl, katsura, hands, swa, sha, swms, shms, bow, ...),
  112 FTEX (GX2 0x431 BC1-sRGB, 0x433 BC3-sRGB, 0x034 BC4, 0x035 BC5), 7 FSKA, 16 FTXP.
- cl skeleton: 42 bones, names identical to GC cl.bdl (link_root, center, body_chn, ..., cl_back); rotations
  stored as Euler XYZ radians (FSKL flags 0x1200). Vertex attrs float32 (p0/n0 xyz, c0 rgba, u0 xy), skin
  indices u32 (i0), weights float (w0).
- LkAnm.bfres: 322 FSKA named as lowercase GC BCK names (tww `assets/GZLE01/res/Object/LkAnm.h` has the index
  enum), 130 FTXP, 155 FVIS.
- WW HIO tuning is in tww `src/d/actor/d_a_player_HIO_data.inc` (e.g. run 17.0 = mMove.field_0x18).
- Both games: 1 unit = 1 cm, Y up, s16 angles, 30 Hz logic. WW Link wall checks 30.1/89.9/125, TP 30/130/~150.
