# ZeldaMix: Wind Waker Link in Twilight Princess

ZeldaMix is a native C++ mod for Dusklight that lets you play *The Legend of Zelda: Twilight Princess* as Wind Waker Link — running `zeldaret/tww`'s `daPy_lk_c` player code alongside your own *The Legend of Zelda: The Wind Waker HD* assets converted on first launch.

ZeldaMix never ships game files, ROMs, or third-party mods. All models, animations, textures, particles, icons, and sounds are converted locally from your own legally obtained game dumps.

This page covers setting it up and playing it. The full guide, with every step and the troubleshooting list, is [docs/SETUP.md](docs/SETUP.md).

## Highlights

- **Wind Waker movement & combat:** `zeldaret/tww` player movement, turn lean, sword combos, spin attacks, Wind Waker parry (against Twilight Princess enemies and the Ganondorf sword duel), shield guard/clang marks, and Wind Waker death animations.
- **HD model, scene lighting & expressions:** Toon-shaded Wind Waker HD Link (`cl`) and equipment lit by Twilight Princess's scene lights, room lights, lantern, and ambient; eye/brow/mouth texture-pattern expressions across gameplay, cutscenes, and sumo; Hero's Shade lessons 2–7 adapted for Wind Waker Link.
- **Items, magic & equipment:** Wind Waker item ring with Wind Waker HD icons and item descriptions (Deku Leaf, Skull Hammer, Fire/Ice/Light Arrows, Telescope, Grappling Hook, Hero's Charm with boss HP bar; the last three work but nothing in a normal playthrough gives them yet), Wind Waker magic meter and magic jars, plus Twilight Princess gear (Clawshot including underwater/actor hanging, Ball and Chain, Spinner, Dominion Rod, Slingshot, Lantern, Wooden Sword, Ordon and Wooden Shields with TP burn rules, empty bottle swings, Iron Boots).
- **Outfits, world interactions & bosses:** Zora Armor swimming and bed-height handling, Magic Armor, sumo wrestling, electric shock damage, quicksand/lava/freeze/fire, Epona riding/herding/jousting/wagon escort, Wolf Link handoffs, and boss/miniboss compatibility through the endgame.
- **Camera & audio:** Wind Waker Z-target arrow, tuned lock-on camera with wall and screen-edge handling, and Wind Waker Link voices, sound effects, battle music, and item-get fanfares via JAudio.

## What you need

- **Windows, 64-bit.**
- **The ZeldaMix download** from this repository's [Releases](../../releases) page: `ZeldaMix_0.1.0_windows_x64.zip`. It is Dusklight, the PC port of Twilight Princess, with ZeldaMix already installed. Nothing has to be built or installed.
- **Twilight Princess (GameCube, USA)** as a disc image (`.iso` or `.rvz`) dumped from your own disc.
- **The Wind Waker HD (Wii U, USA v0)**, extracted from your own copy: the folder that holds `code`, `content` and `meta`. A EUR dump converts too, but then Wind Waker Link has no sounds of his own (the sound banks are read from the USA folder `content/Cafe/US/AudioRes/JAudioRes`).
- **The four packs** below: Blue Tunic, Link with red clothes, Vacation Link and Dusklight HD.
- About 150 MB of disk space for the download unpacked, plus about 40 MB for the converted files and 3.8 GB for Dusklight HD.

## Required packs

Four mods by other people complete ZeldaMix. It does not bundle them (each is under CC BY-NC-ND 4.0). Download each from its own page and unpack **the whole download** into its folder under `data` in the unzipped ZeldaMix folder. You do not pick out a subfolder: each folder is searched at any depth for the one file that is used, and everything else in the download is ignored. The folders are already there, each with a note that names its pack.

| Pack | Download | Unpack the whole download into | File that is used |
| --- | --- | --- | --- |
| **Blue Tunic**, by rs9f. Wind Waker Link's Zora Armor: a blue tunic | <https://gamebanana.com/mods/523301> (`blue_tunic_427bb.zip`) | `data\mod_data\com.zeldamix.wwlink\packs\zora\` | `permanent_3d.pack` (25 MB) |
| **Link with red clothes**, by Fangal_Airbag. Wind Waker Link's Magic Armor: red clothes | <https://gamebanana.com/mods/248071> (`red_link_b864a.zip`) | `data\mod_data\com.zeldamix.wwlink\packs\magic\` | `permanent_3d.pack` (25 MB) |
| **Vacation Link**, by BigSharkZ. Wind Waker Link's sumo outfit: bare chest and shorts | <https://gamebanana.com/mods/250751> (`vacation_link.zip`) | `data\mod_data\com.zeldamix.wwlink\packs\sumo\` | `Link.arc` (1.5 MB) |
| **Dusklight HD**, by TIREDnONFIRE. HD textures for Twilight Princess's world, characters and HUD | <https://gamebanana.com/mods/722358> (version 1.50: two `.7z` archives, unpack both) | `data\texture_replacements\` | every `.dds` and `.png`, in the folders `1` to `4` |

With all four unpacked, the `data` folder looks like this:

```text
data\
  mod_data\com.zeldamix.wwlink\packs\
    zora\
      Blue Tunic\
        content\Common\Pack\permanent_3d.pack   <- used
        rules.txt                               (ignored)
    magic\
      Pack\permanent_3d.pack                    <- used
    sumo\
      Link.arc                                  <- used
      metadata.txt, preview\                    (ignored)
  texture_replacements\
    1 - Characters & Enemies\                   <- used, with all subfolders
    2 - Environments & Objects\                 <- used
    3 - Cutscenes & Missions\                   <- used
    4 - UI & HUD\                               <- used
```

- **Blue Tunic, Link with red clothes and Vacation Link** are Wind Waker mods that ZeldaMix converts on the next launch. If you would rather copy only the one file, put it anywhere inside the pack's folder.
- **Dusklight HD** is a texture pack that Dusklight itself loads: every `.dds` and `.png` under `texture_replacements`, at any depth, so an extra folder around the four is fine. Version 1.50 was used with ZeldaMix (about 3.8 GB unpacked). Do **not** copy its folder `6 - Inactive Alt Textures`: copying it switches those alternative textures on.

Checksums, licences and what ZeldaMix uses of each are in [CREDITS.md](CREDITS.md).

## Install

1. Download `ZeldaMix_0.1.0_windows_x64.zip` from the [Releases](../../releases) page and unzip it anywhere. Keep the folder together: `dusklight.exe` finds the mod and its `data` folder beside it.
2. Unpack the four required packs into their folders under `data` ("Required packs" above).
3. Start `dusklight.exe`. Choose **Select Disc Image** and pick your Twilight Princess image.
4. Open **Mods** and select **ZeldaMix: Wind Waker Link**; its status should read **Active**. In its panel, under **Wind Waker HD**, set **Wind Waker HD folder (code, content, meta)** to your extracted Wind Waker HD folder.
5. Press **Play** and start or load a game. The first time, you see "Preparing Wind Waker Link from your Wind Waker HD files (first launch only)..." while Twilight Princess's own Link still plays; when "Wind Waker Link is ready." appears, Wind Waker Link takes over.

Settings, saves and the converted files stay in the `data` folder of the download (the converted files in `data\mod_data\com.zeldamix.wwlink\wwhd_link\`). The conversion runs again only when a new mod version changes the converter or when you add or remove a pack; to force it (for example after switching to another Wind Waker HD dump), delete that `wwhd_link` folder.

To turn the mod off, press **Disable** in **Mods** and restart Dusklight. Saves made with the mod still load without it.

**Already have Dusklight?** The release also offers the mod file alone, `zeldamix_wwlink.dusk`: copy it into the `mods` folder of your Dusklight data folder (by default `%APPDATA%\TwilitRealm\Dusklight\mods`), and put the packs under that data folder instead. The mod was made against Dusklight commit `34a144a493` (v2.0.3 plus two commits); other versions are untested.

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

## Development

Playing needs none of this. To change the mod, [docs/SETUP.md](docs/SETUP.md) (section 3) has the build from source; the layout of the source is above.

ZeldaMix's own C++ and Python follow the Google style guides. The exceptions, the lint settings, and how to check a change are in [docs/STYLE.md](docs/STYLE.md); names and files renamed by the style work are listed in [docs/RENAMES.tsv](docs/RENAMES.tsv).

## License

No license is set for ZeldaMix's own code (all rights reserved).
