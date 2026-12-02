# ZeldaMix: Wind Waker Link in Twilight Princess

ZeldaMix is a native C++ mod for Dusklight that lets you play *The Legend of Zelda: Twilight Princess* as Wind Waker Link — running `zeldaret/tww`'s `daPy_lk_c` player code alongside your own *The Legend of Zelda: The Wind Waker HD* assets converted on first launch.

ZeldaMix never ships game files, ROMs, or third-party mods. All models, animations, textures, particles, icons, and sounds are converted locally from your own legally obtained game dumps.

This page covers setting it up and playing it. The full guide, with every step, the troubleshooting list and the build from source, is [docs/SETUP.md](docs/SETUP.md).

## Highlights

- **Wind Waker movement & combat:** `zeldaret/tww` player movement, turn lean, sword combos, spin attacks, Wind Waker parry (against Twilight Princess enemies and the Ganondorf sword duel), shield guard/clang marks, and Wind Waker death animations.
- **HD model, scene lighting & expressions:** Toon-shaded Wind Waker HD Link (`cl`) and equipment lit by Twilight Princess's scene lights, room lights, lantern, and ambient; eye/brow/mouth texture-pattern expressions across gameplay, cutscenes, and sumo; Hero's Shade lessons 2–7 adapted for Wind Waker Link.
- **Items, magic & equipment:** Wind Waker item ring with Wind Waker HD icons and item descriptions (Deku Leaf, Skull Hammer, Fire/Ice/Light Arrows, Telescope, Grappling Hook, Hero's Charm with boss HP bar; the last three work but nothing in a normal playthrough gives them yet), Wind Waker magic meter and magic jars, plus Twilight Princess gear (Clawshot including underwater/actor hanging, Ball and Chain, Spinner, Dominion Rod, Slingshot, Lantern, Wooden Sword, Ordon and Wooden Shields with TP burn rules, empty bottle swings, Iron Boots).
- **Outfits, world interactions & bosses:** Zora Armor swimming and bed-height handling, Magic Armor, sumo wrestling, electric shock damage, quicksand/lava/freeze/fire, Epona riding/herding/jousting/wagon escort, Wolf Link handoffs, and boss/miniboss compatibility through the endgame.
- **Camera & audio:** Wind Waker Z-target arrow, tuned lock-on camera with wall and screen-edge handling, and Wind Waker Link voices, sound effects, battle music, and item-get fanfares via JAudio.

## What you need

- **Windows, 64-bit.**
- **Dusklight**, the PC port of Twilight Princess ([TwilitRealm/dusklight](https://github.com/TwilitRealm/dusklight)), at commit `34a144a493` (v2.0.3 plus two commits). That is the build the mod was made and tested against; the mod hooks Dusklight's game code, so another version may need a rebuild of the mod.
- **Twilight Princess (GameCube, USA)** as a disc image (`.iso` or `.rvz`) dumped from your own disc.
- **The Wind Waker HD (Wii U, USA v0)**, extracted from your own copy: the folder that holds `code`, `content` and `meta`. A EUR dump converts too, but then Wind Waker Link has no sounds of his own (the sound banks are read from the USA folder `content/Cafe/US/AudioRes/JAudioRes`).
- **The two tunic packs** below: Blue Tunic and Link with red clothes.
- About 40 MB of disk space for the converted files.

## Required tunic packs

Wind Waker Link's Zora Armor and Magic Armor come from two Wind Waker mods by other people. ZeldaMix does not bundle them (each is under CC BY-NC-ND 4.0): download each from its own page and unzip it into its folder. "Data folder" is Dusklight's, by default `%APPDATA%\TwilitRealm\Dusklight`; create the folders if they are missing. A pack may sit at any depth inside its folder, and ZeldaMix converts it on the next launch.

| Pack | What it is | Download | Where it goes (in the data folder) |
| --- | --- | --- | --- |
| Blue Tunic, by rs9f | Wind Waker Link's Zora Armor: a blue tunic | <https://gamebanana.com/mods/523301> (`blue_tunic_427bb.zip`) | `mod_data\com.zeldamix.wwlink\packs\zora\` |
| Link with red clothes, by Fangal_Airbag | Wind Waker Link's Magic Armor: red clothes | <https://gamebanana.com/mods/248071> (`red_link_b864a.zip`) | `mod_data\com.zeldamix.wwlink\packs\magic\` |

## Optional add-ons

Not needed to play and not bundled; other people's mods, each under CC BY-NC-ND 4.0.

| Add-on | What it adds | Download | Where it goes (in the data folder) |
| --- | --- | --- | --- |
| Vacation Link, by BigSharkZ | bare chest and shorts for sumo (without it, Link wrestles in his own clothes) | <https://gamebanana.com/mods/250751> (`vacation_link.zip`) | `mod_data\com.zeldamix.wwlink\packs\sumo\` |
| Dusklight HD, by TIREDnONFIRE | HD textures for Twilight Princess's world, characters and HUD | <https://gamebanana.com/mods/722358> | `texture_replacements\` |

- **Vacation Link** is a Wind Waker mod that ZeldaMix converts, like the two tunic packs.
- **Dusklight HD** is a texture pack for Dusklight itself, not for ZeldaMix: Dusklight loads every `.dds` and `.png` under `texture_replacements`. It does not change Wind Waker Link. Version 1.50 was used with ZeldaMix (about 3.8 GB unpacked). Leave out its folder `6 - Inactive Alt Textures`: copying it switches those alternative textures on.

Checksums, licences and what ZeldaMix uses of each are in [CREDITS.md](CREDITS.md).

## Install

For a ready-made mod file, `zeldamix_wwlink.dusk` (to make one yourself, see "Building from Source" below).

1. Get Dusklight and check that it runs your Twilight Princess image: on its start screen choose **Select Disc Image**, then **Play**. Close it again. With a ZeldaMix run kit, start `dusklight\dusklight.exe` from the kit: it is the tested build and needs nothing installed. Otherwise see Dusklight's own install guide, <https://twilitrealm.dev/install/> (an official release was not tested with this mod file).
2. Copy `zeldamix_wwlink.dusk` into the `mods` folder of Dusklight's data folder: `%APPDATA%\TwilitRealm\Dusklight\mods\`. Create the folder if it is missing.
3. Unzip the two tunic packs into `mod_data\com.zeldamix.wwlink\packs\zora\` and `mod_data\com.zeldamix.wwlink\packs\magic\` in the data folder ("Required tunic packs" above).
4. Start Dusklight and open **Mods**. Select **ZeldaMix: Wind Waker Link**; its status should read **Active** (if it reads **Disabled**, press **Enable**).
5. In the mod's panel, under **Wind Waker HD**, set **Wind Waker HD folder (code, content, meta)** to your extracted Wind Waker HD folder.
6. Start or load a game. The first time, you see "Preparing Wind Waker Link from your Wind Waker HD files (first launch only)..." while Twilight Princess's own Link still plays; when "Wind Waker Link is ready." appears, Wind Waker Link takes over.

The converted files go to `mod_data\com.zeldamix.wwlink\wwhd_link\` in the data folder. The conversion runs again only when a new mod version changes the converter or when you add or remove a pack; to force it (for example after switching to another Wind Waker HD dump), delete that `wwhd_link` folder.

To turn the mod off, press **Disable** in **Mods** and restart Dusklight. Saves made with the mod still load without it.

## Playing

Button names are Dusklight's GameCube names; your keyboard or controller mapping is set in Dusklight.

- **Moves:** A rolls while running. B swings Wind Waker's sword combo; hold B and let go for a spin attack. L locks on; while locked on, A is a jump attack, A with the stick sideways hops aside, A with the stick back is a backflip. R crouches or raises the shield.
- **Parry:** lock on to an enemy; when the A button reads **Parry** during its attack, press A.
- **Switch between Wind Waker Link and Twilight Princess Link:** press Start for the Collection screen, move to **Switch Link** (between Save and Options), press A and close the menu. It works only while Link stands on the ground, and the choice is saved with your file.
- **Twilight Princess's items** all work in his hands.
- **Wind Waker's items** sit on a second page of the item ring: open the ring (D-pad up or down) and press **Z** to flip between "Wind Waker items" and "Twilight items". Fire, Ice and Light Arrows combine with the Hero's Bow (R on the arrows), like Bomb Arrows.
- **Getting them:** the Hero's Shade's lessons 2 to 7 give Wind Waker Link the Deku Leaf, the Skull Hammer, Fire Arrows, Ice Arrows, Light Arrows and the Hurricane Spin, in that order.
- **Magic:** the Deku Leaf brings Wind Waker's magic meter, drawn under the hearts; grass, pots and enemies then also drop magic jars.
- **Fullscreen:** F11.

**Known gaps:** nothing in a normal playthrough gives the Telescope, the Grappling Hook or the Hero's Charm yet (they work, through a developer switch only); magic stays at 16 points; 15 of his rarer voice lines are silent; in canoe rides Twilight Princess Link is shown.

Outfits, Epona, the wolf, what the save holds, and what to do when something goes wrong are in [docs/SETUP.md](docs/SETUP.md).

## Building from Source

You need Windows x64, Visual Studio with the C++ tools (MSVC `cl`; `clang-cl` is untested), CMake 3.25+, Ninja, and a built Dusklight checkout that provides `dusklight_imports.lib`.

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
