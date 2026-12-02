# ZeldaMix: Wind Waker Link in Twilight Princess

ZeldaMix is a native C++ mod for Dusklight that lets you play *The Legend of Zelda: Twilight Princess* as Wind Waker Link — running `zeldaret/tww`'s `daPy_lk_c` player code alongside your own *The Legend of Zelda: The Wind Waker HD* assets converted on first launch.

ZeldaMix never ships game files, ROMs, or third-party mods. All models, animations, textures, particles, icons, and sounds are converted locally from your own legally obtained game dumps.

**Setting it up and playing it: [docs/SETUP.md](docs/SETUP.md)** (what you need, installing a ready-made build, building from source, controls, troubleshooting, known gaps).

## Highlights

- **Wind Waker movement & combat:** `zeldaret/tww` player movement, turn lean, sword combos, spin attacks, Wind Waker parry (against Twilight Princess enemies and the Ganondorf sword duel), shield guard/clang marks, and Wind Waker death animations.
- **HD model, scene lighting & expressions:** Toon-shaded Wind Waker HD Link (`cl`) and equipment lit by Twilight Princess's scene lights, room lights, lantern, and ambient; eye/brow/mouth texture-pattern expressions across gameplay, cutscenes, and sumo; Hero's Shade lessons 2–7 adapted for Wind Waker Link.
- **Items, magic & equipment:** Wind Waker item ring with Wind Waker HD icons and item descriptions (Deku Leaf, Skull Hammer, Fire/Ice/Light Arrows, Telescope, Grappling Hook, Hero's Charm with boss HP bar; the last three work but nothing in a normal playthrough gives them yet), Wind Waker magic meter and magic jars, plus Twilight Princess gear (Clawshot including underwater/actor hanging, Ball and Chain, Spinner, Dominion Rod, Slingshot, Lantern, Wooden Sword, Ordon and Wooden Shields with TP burn rules, empty bottle swings, Iron Boots).
- **Outfits, world interactions & bosses:** Zora Armor swimming and bed-height handling, Magic Armor, sumo wrestling, electric shock damage, quicksand/lava/freeze/fire, Epona riding/herding/jousting/wagon escort, Wolf Link handoffs, and boss/miniboss compatibility through the endgame.
- **Camera & audio:** Wind Waker Z-target arrow, tuned lock-on camera with wall and screen-edge handling, and Wind Waker Link voices, sound effects, battle music, and item-get fanfares via JAudio.

## Requirements

- **Dusklight** at commit `34a144a493` (v2.0.3 plus two commits), with its C++ mod SDK. The mod hooks Dusklight's game code, so another Dusklight version may need a rebuild of the mod.
- **The Legend of Zelda: Twilight Princess (USA)** GameCube dump (`.rvz` / `.iso`) for Dusklight
- **The Legend of Zelda: The Wind Waker HD (Wii U, USA v0)** extracted dump (folder containing `code/`, `content/`, and `meta/`)
  - **Region note (USA v0 vs. EUR):** Models, animations, textures, particles, and 2D item packs are read from `content/Common/Pack/permanent_3d.pack`, `content/Common/Pack/permanent_2d_*.pack`, `content/Common/Particle/Particle.szs`, and `content/Common/ProgramTexture/ProgramTexture.szs`. However, Wind Waker's JAudio sound banks (voices, SFX, battle music, fanfares) are currently read from `content/Cafe/US/AudioRes/JAudioRes`. A **USA v0** dump is therefore required for full Wind Waker audio; on a EUR dump, visual assets convert normally while audio conversion is skipped (`sound/failed.txt`).
- **Build toolchain (to build from source):** Windows x64, CMake 3.25+, Ninja, MSVC (`cl`; `clang-cl` is untested), and a built Dusklight checkout providing `dusklight_imports.lib`.

## Building from Source

The mod lives in `mod/` (`mod/CMakeLists.txt`) and builds against Dusklight's `sdk/` using `add_mod(zeldamix_wwlink ...)`. `zeldaret/tww`'s player sources are already vendored in `mod/third_party/tww/`.

Run this in an x64 Native Tools Command Prompt for Visual Studio, from the repository root, with the built Dusklight checkout in a folder named `dusklight` next to this repository:

```bat
cmake -S mod -B build/mod -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL
cmake --build build/mod
```

If Dusklight is somewhere else, add `-DDUSK_DIR=C:/path/to/dusklight -DDUSK_GAME_EXE=C:/path/to/dusklight/build/windows-msvc-relwithdebinfo/dusklight_imports.lib` to the first command. The package comes out as `build/mod/mods/zeldamix_wwlink.dusk`. [docs/SETUP.md](docs/SETUP.md) has the full steps, including building Dusklight.

For asset-converter development without launching Dusklight, a standalone CLI harness is also provided in `tools/convert_cli/`:

```powershell
cmake -S tools/convert_cli -B build-convert -G Ninja
cmake --build build-convert
```

## Installation & First Launch

1. Copy the built mod package (`zeldamix_wwlink.dusk`) into the `mods` folder of Dusklight's data folder (by default `%APPDATA%\TwilitRealm\Dusklight\mods`) and launch Dusklight.
2. Open Dusklight's **Mods** menu and enable **ZeldaMix: Wind Waker Link** (`com.zeldamix.wwlink`).
3. In the mod's settings panel, set **Wind Waker HD folder (code, content, meta)** (`wwhdGameDir`) to your extracted Wind Waker HD (USA v0) folder.
4. On first launch (and whenever the converter version or optional packs change), ZeldaMix converts the required Wind Waker HD assets in the background into `<data folder>/mod_data/com.zeldamix.wwlink/wwhd_link/`. Changing the Wind Waker HD folder after a successful conversion does not convert again: delete that `wwhd_link` folder to force it.

## Optional Packs

ZeldaMix supports optional community-made tunic and sumo packs (Blue Tunic for Zora Armor, Link with red clothes for Magic Armor, and Vacation Link for sumo wrestling). None of these packs are bundled with ZeldaMix — download them yourself and unzip each into `<data folder>/mod_data/com.zeldamix.wwlink/packs/<zora|magic|sumo>/`, and ZeldaMix will convert them on the next launch.

[docs/SETUP.md](docs/SETUP.md) ("Optional add-ons") links each pack's download page next to the folder it goes into, together with the optional Dusklight HD texture pack. See [CREDITS.md](CREDITS.md) for checksums, licenses, and upstream project attributions.

## Source layout

```text
mod/                         the mod: CMakeLists.txt (sources in link order), mod.json
  src/                       ZeldaMix's own C++
    mod.cc, mod.h            entry points (load, per-frame update, unload) and what every part shares
    mod_state.cc             first-launch conversion on a background thread, then loading HD Link
    mods_menu_panel.cc       the mod's panel in Dusklight's Mods menu (the Wind Waker HD folder)
    tp_player_hooks.cc, .h   the hooks on TP's player (daAlink_c): when WW Link runs and is drawn
    hd_link.cc, .h           HD Link's model: loaded, posed and drawn with TP's lights
    dev_tools/               the dev.log trace, and lab tools (pad scripts, keyboard stick, stall
                             watchdog, dumps) that run only when their ZM_DEV_* switch is set
    generated/               headers made from sheets/*.json by tools/sheets.py (never edit them)
    wwhd_converter/          reads the player's Wind Waker HD dump, writes J3D files TP's engine loads
    ww_link/                 Wind Waker Link at run time
      player_unit.cc, .h     the player unit: tww's daPy_lk_c and the parts below, compiled as one file
      player_unit/           the .inc parts of the player unit (inside namespace ww)
        link_switch.inc      the switch between WW Link and TP Link, and the Collection screen preview
        engine/              Wind Waker engine calls answered by TP's engine; generated and tww data tables
        moves/               body, face, head turn, shadow, clothes, grabs and lifts, ledges, rolls,
                             parry, ending blow, the sword TP takes away, knock-back, death
        ww_items/            his own items: hosted item actors, arrows, bombs, hookshot, grappling hook
        tp_items/            TP's items in his hands: shields, Wooden Sword, slingshot, lantern,
                             bottles, rod, Iron Boots, Ball and Chain, Spinner, Dominion Rod, ice leaf
                             board, Zora Armor swimming, Magic Armor
        tp_world/            TP's world: Epona, the wolf, Midna's call, sumo, Gorons, cannons, call
                             grass, twilight gates, switches, quicksand, damage kinds
        cutscenes/           his poses and faces in TP's events and cutscenes
        lab/                 lab-only tools that must live in the unit
        excluded/            stubs for tww player parts the build leaves out (made by tools/ww_exclude.py)
      particle_unit.cc, .h   Wind Waker's particle runtime (tww's JParticle), compiled as one file
      tp_bridge.cc, .h       the bridge between his code (namespace ww) and TP's world
      resources.cc, .h       his converted archives, answered by tww's resource indices
      tp_side_modules.h      the entry points of the modules below that have no header of their own
                             (8 have one: sound, battle music, lock-on camera, parry, Hero's Charm,
                             magic meter, item ring, Hero's Shade lessons)
      link_switch_button.cc  the Switch Link button in TP's Collection screen
      audio/                 his sounds, voices, battle music and item-get fanfare
      camera/                the lock-on camera, the Z-target arrow and the item cameras
      moves/                 parry windows, guard, lift and grabs for TP's actors
      ww_items/              his items as TP actors (arrows, magic arrows, bombs, boomerang, hookshot,
                             Deku Leaf, Skull Hammer, Telescope, Hero's Charm), the WW item ring, the
                             magic meter and the Hero's Charm boss bar
      tp_items/              TP's items he holds (the fishing rod)
      tp_world/              TP's world reacting to him: Gorons, Epona, sumo, the wolf, ball switches
      cutscenes/             the Hero's Shade lessons, their text and their lab previews
  third_party/tww/           zeldaret/tww's player and particle code (CC0), changed only by tools/ww_*.py
sheets/                      design sheets (JSON): hooks, moves, items, assets; checked by tools/sheets.py
tools/                       Python tools: sheets, the port tools for the vendored tree, generators
  convert_cli/               the converter as a stand-alone program (no game needed)
  fmt/                       the formatting scripts (fmt.sh, fmtcheck.sh)
docs/                        SETUP.md (setting up and playing), STYLE.md (code style and its exceptions),
                             RENAMES.tsv (old to new names)
```

`mod/third_party/tww/README.md` predates the folder rename: it tells you to
run `git log -p` on its own folder and names `mod/src/ww/compat` (now
`mod/src/ww_link/player_unit`). It belongs to the verbatim vendored files,
which only the port tools change. The vendored tree's full history is
`git log -p -- mod/ww/tww mod/third_party/tww`.

TP's own player, `daAlink_c`, stays the registered player: every TP actor,
event and menu keeps talking to it. `tp_player_hooks.cc` hooks it so that Wind
Waker's player code runs and is drawn in its place while TP's state follows
him. That code is the vendored decomp, compiled as one translation unit,
`ww_link/player_unit.cc`, whose parts are the `.inc` files under
`ww_link/player_unit/`; it is built against TP's headers through
`player_unit/engine/`. The `.cc` files in the other folders of `ww_link/` are
separate units built against TP's headers alone: each one hooks the TP
actors, menus or sounds that must answer to Wind Waker Link. `wwhd_converter/`
turns the player's Wind Waker HD dump into files TP's engine can load, on
first launch, into the mod's data folder.

## Code Style

ZeldaMix's own C++ and Python follow the Google style guides. The exceptions, the lint settings, and how to check a change are in [docs/STYLE.md](docs/STYLE.md); names and files renamed by the style work are listed in [docs/RENAMES.tsv](docs/RENAMES.tsv).

## License

No license is set for ZeldaMix's own code (all rights reserved).
