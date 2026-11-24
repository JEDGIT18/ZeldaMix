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
