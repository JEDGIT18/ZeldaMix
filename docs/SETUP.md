# Setting up and playing ZeldaMix

ZeldaMix lets you play *The Legend of Zelda: Twilight Princess* as Wind Waker Link. It is a
native C++ mod for [Dusklight](https://github.com/TwilitRealm/dusklight), the PC port of
Twilight Princess. On first launch it converts Link's model, animations, sounds and effects
from your own *Wind Waker HD* files. The mod ships no game files: you bring both games.

This guide covers what you need, how to install the download, how to build it yourself,
what changes in play, and what to do when something goes wrong.

## 1. What you need

- **Windows, 64-bit.** The mod has only been built and tested on Windows (MSVC, D3D12).
- **The ZeldaMix download**, `ZeldaMix_0.1.0_windows_x64.zip`, from the repository's Releases
  page. It is Dusklight with ZeldaMix already installed: nothing has to be built or
  installed. The Dusklight in it is commit `34a144a493` (version 2.0.3 plus two commits), the
  build ZeldaMix was made and tested against. The mod hooks Dusklight's game code directly,
  so with another Dusklight version the mod may need a rebuild (section 3).
- **Twilight Princess, GameCube, USA**, as a disc image (`.iso` or `.rvz`) dumped from your
  own disc. Dusklight reads it directly.
- **Wind Waker HD, Wii U, USA, version 0** (title ID `0005000010143500`), extracted from your
  own copy. "Extracted" means the decrypted game folder that holds three folders: `code`,
  `content` and `meta`. ZeldaMix needs that top folder, not `content` alone.
  - **Region:** models, animations, textures, icons and particles are read from
    `content/Common/...` and convert from a USA or EUR dump. Wind Waker's sound banks
    (voices, sound effects, battle music, item fanfares) are read from
    `content/Cafe/US/AudioRes/JAudioRes`, which only the USA dump has. On a EUR dump the
    game is playable, but Wind Waker Link's own sounds are missing.
- **The four packs** below: Blue Tunic, Link with red clothes, Vacation Link and
  Dusklight HD.
- **Disk space:** about 40 MB for the converted files and 1.5 MB for the mod file. Building
  from source needs much more: about 3.5 GB for Dusklight's build folder and about 240 MB for
  the mod's.

### Required packs

Four mods by other people complete ZeldaMix. It does not bundle them (each is under CC BY-NC-ND 4.0). Download each from its own page and unpack **the whole download** into its folder in the data folder (section 2). You do not pick out a subfolder: each folder is searched at any depth for the one file that is used, and everything else in the download is ignored. Create the folders if they are missing. Checksums and licences are in [CREDITS.md](../CREDITS.md).

| Pack | Download | Unpack the whole download into | File that is used |
| --- | --- | --- | --- |
| **Blue Tunic**, by rs9f. Wind Waker Link's Zora Armor: a blue tunic | <https://gamebanana.com/mods/523301> (`blue_tunic_427bb.zip`) | `mod_data\com.zeldamix.wwlink\packs\zora\` | `permanent_3d.pack` (25 MB) |
| **Link with red clothes**, by Fangal_Airbag. Wind Waker Link's Magic Armor: red clothes | <https://gamebanana.com/mods/248071> (`red_link_b864a.zip`) | `mod_data\com.zeldamix.wwlink\packs\magic\` | `permanent_3d.pack` (25 MB) |
| **Vacation Link**, by BigSharkZ. Wind Waker Link's sumo outfit: bare chest and shorts | <https://gamebanana.com/mods/250751> (`vacation_link.zip`) | `mod_data\com.zeldamix.wwlink\packs\sumo\` | `Link.arc` (1.5 MB) |
| **Dusklight HD**, by TIREDnONFIRE. HD textures for Twilight Princess's world, characters and HUD | <https://gamebanana.com/mods/722358> (version 1.50: two `.7z` archives, unpack both) | `texture_replacements\` | every `.dds` and `.png`, in the folders `1` to `4` |

With all four unpacked, the data folder looks like this:

```text
<data folder>\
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

## 2. Install

Dusklight keeps its user files (settings, saves, mods, the mod's files) in its **data
folder**. In the ZeldaMix download that is the `data` folder next to `dusklight.exe`. This
guide's "data folder" means that folder.

1. Download `ZeldaMix_0.1.0_windows_x64.zip` from the repository's Releases page and unzip it
   anywhere. Keep the folder together: `dusklight.exe` finds the mod and `data` beside it.
2. Unpack the four required packs into their folders in the data folder (section 1,
   "Required packs"): the three outfit packs under
   `data\mod_data\com.zeldamix.wwlink\packs\`, Dusklight HD into
   `data\texture_replacements\`. The folders are already there, each with a note.
3. Start `dusklight.exe`. On its start screen choose **Select Disc Image** and pick your
   Twilight Princess image.
4. Open **Mods** (a button on the start screen, or the **Mods** tab of the in-game menu bar)
   and select **ZeldaMix: Wind Waker Link** (`com.zeldamix.wwlink`). The status should read
   **Active**. If it reads **Disabled**, press **Enable**.
5. In the mod's panel, under **Wind Waker HD**, use the folder picker
   **Wind Waker HD folder (code, content, meta)** and choose your extracted Wind Waker HD
   folder (the one that contains `code`, `content` and `meta`).
6. Press **Play** and start or load a game.

**With your own Dusklight instead of the download:** the release also offers the mod file
alone, `zeldamix_wwlink.dusk`. Copy it into the `mods` folder of your Dusklight data folder
(by default `%APPDATA%\TwilitRealm\Dusklight\mods`; create it if it is missing) and put
the packs under that data folder. Use Dusklight at commit `34a144a493`; other versions,
official releases included, were not tested with this mod file.

### What happens on first launch

As soon as the folder is set, ZeldaMix converts the files it needs in the background. You
see a notice:

> Preparing Wind Waker Link from your Wind Waker HD files (first launch only)...

Until the conversion is done, Twilight Princess's own Link plays as normal. When it ends you
see **"Wind Waker Link is ready."** and Wind Waker Link takes over. On the test machine the
files were written in a few seconds; your time depends on your disk and processor.

The converted files go to the mod's data folder:

```text
data\mod_data\com.zeldamix.wwlink\
  wwhd_link\      the converted files (models, anims, sound, particle, icons, ...)
    manifest.txt  written last; records the converter version and which packs were found
  packs\          the three outfit packs (section 1)
  dev.log         the mod's trace of this session
```

The conversion runs again by itself only when a new mod version changes the converter, or
when you add or remove a pack.

### How to tell it worked

- You saw "Wind Waker Link is ready." and you now control the toon-shaded Wind Waker Link.
- `wwhd_link\manifest.txt` exists.
- `dev.log` contains the line `Link is run by: WW Link`.

## 3. Build from source

Only needed to change the mod. To play, use the download (section 2).

### Prerequisites

- **Visual Studio 2026** (Community or Build Tools) with the C++ desktop workload, the
  Windows 11 SDK and the C++ CMake tools (which bring CMake and Ninja). The mod needs
  **CMake 3.25+** and **Ninja**, and builds with MSVC (`cl`). `clang-cl` may work but was not
  tested.
- **Git**, and **Python 3** for Dusklight's build.
- **Python 3.10 or later** (3.11 is checked) only if you change the design sheets (below).
  The mod's CMake build itself runs no Python: the generated headers in
  `mod/src/generated/` are committed.

Run every command below in an **x64 Native Tools Command Prompt for VS**, so that `cl`, CMake
and Ninja are on the path.

### Step 1: build Dusklight

The mod links against Dusklight's import library, `dusklight_imports.lib`, and includes
Dusklight's mod SDK (`sdk/`) and game headers. Build Dusklight first, at the tested commit:

```bat
git clone --recursive https://github.com/TwilitRealm/dusklight.git
cd dusklight
git checkout 34a144a493
git submodule update --init --recursive
cmake --preset windows-msvc-relwithdebinfo
cmake --build --preset windows-msvc-relwithdebinfo
```

This produces `build\windows-msvc-relwithdebinfo\dusklight.exe` and
`build\windows-msvc-relwithdebinfo\dusklight_imports.lib`. Dusklight's own build notes are in
its `docs/building.md`.

### Step 2: build the mod

The easiest layout puts the Dusklight checkout next to your clone of this repository (two
sibling folders). Then `mod/CMakeLists.txt` finds it without options. From the root of this
repository:

```bat
cmake -S mod -B build/mod -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL
cmake --build build/mod
```

If Dusklight is somewhere else, add both paths to the first command:

```bat
-DDUSK_DIR=C:/path/to/dusklight -DDUSK_GAME_EXE=C:/path/to/dusklight/build/windows-msvc-relwithdebinfo/dusklight_imports.lib
```

The package comes out as **`build\mod\mods\zeldamix_wwlink.dusk`**. Install it as in
section 2. Rebuild the mod whenever you update or rebuild Dusklight at another commit.

### Notes for changes

- **New source file:** every `.cc` under `mod/src/` must be listed in `ZM_SOURCES` in
  `mod/CMakeLists.txt`. Add a new file at the end of the list (the list is in link order and
  is never sorted). Configuring stops with an error naming any file that is missing from the
  list, or listed but missing on disk.
- **Design sheets:** if you edit `sheets/*.json`, regenerate the headers with
  `python tools\sheets.py gen`. `python tools\sheets.py preflight` checks the sheets against
  the code; it also expects a `zeldaret/tww` checkout named `tww` and the Dusklight checkout
  named `dusklight` next to the repository folder.
- **Running your build:** `dusklight.exe` takes the disc image as its first argument,
  `--mods <folder>` to use another mods folder, `--user-dir <folder>` for another data folder,
  and `--cvar name=value` to override a setting for one session.
- **The converter alone:** `tools/convert_cli/` builds the asset converter as a stand-alone
  program, for work on it without starting Dusklight:
  `cmake -S tools/convert_cli -B build-convert -G Ninja`, then `cmake --build build-convert`.
- **The download:** it is Dusklight's build folder reduced to what runs (the program, its
  libraries, `res/`, `bundled_mods/`), a file `data_location.json` holding
  `{"version": 1, "mode": "portable"}`, which makes Dusklight use the `data` folder beside
  it, and the mod package in `data\mods\`.

## 4. Playing

Everything below assumes Dusklight's GameCube button names (A, B, X, Y, L, R, Z, Start,
D-pad). Your keyboard or controller mapping is set in Dusklight.

### Wind Waker Link's moves

He moves and fights with Wind Waker's own player code: its run speed, turns and sword.

- **Roll:** A while running.
- **Sword:** B for Wind Waker's combo. Hold B and let go for a spin attack.
- **Lock on:** L. While locked on: A for a jump attack, A with the stick sideways to hop
  aside, A with the stick back for a backflip.
- **Shield:** R crouches; with sword and shield out, R raises the shield, and L + R guards.
- **Parry:** lock on to an enemy. When the A button reads **Parry** during its attack, press A:
  he jumps over an overhead blow or rolls around a side swing and strikes. Bokoblins,
  Bulblins, Lizalfos, Dynalfos, Stalfos, Darknuts, Aeralfos, King Bulblin on foot and
  Ganondorf in the final sword duel offer it.

His swords and shields follow what you equip in Twilight Princess: the Ordon Sword is his
Hero's Sword, the Master Sword and Light Sword are his Master Sword, and the Hylian Shield is
his Mirror Shield. The Wooden Sword, Wooden Shield and Ordon Shield use Twilight Princess's
own models.

### Switching between Wind Waker Link and Twilight Princess Link

1. Press Start to open the Collection screen.
2. Move to **Switch Link**, the button between Save and Options (left / right reaches it;
   the mouse does not).
3. Press A, then close the menu. The swap happens when the menu closes.

You can only switch while Link stands on the ground: not while swimming, climbing, riding,
carrying something, as the wolf or during an event. Otherwise the button is greyed and reads
"You can switch Link only while standing on the ground." The choice is saved with your file.

Twilight Princess Link plays plain Twilight Princess: the Wind Waker item ring page and the
magic meter are hidden and Wind Waker items cannot be used. Your Wind Waker items and magic
are kept for when you switch back. The Collection screen's preview shows whichever Link is
active.

### Twilight Princess's items

All of Twilight Princess's items work in his hands. Where Wind Waker has a match, he uses
Wind Waker's item with Twilight Princess's rules (Gale Boomerang, Hero's Bow, Clawshot and
Double Clawshot, bombs, Iron Boots, bottles). The rest are Twilight Princess's own, held and
posed by him: Slingshot, Lantern, Fishing Rod, Spinner, Ball and Chain, Dominion Rod.

### The Wind Waker item ring

Wind Waker's own items sit on a second page of Twilight Princess's item ring.

1. Open the item ring as usual (D-pad up or down).
2. Press **Z** to flip between "Wind Waker items" and "Twilight items". The hint appears once
   you own a Wind Waker item. The ring reopens on the page you used last.
3. Set an item on X or Y as with any Twilight Princess item. A shows its description.
4. **Magic arrows:** with the Hero's Bow on X or Y, hover Fire, Ice or Light Arrows and press
   R to combine them with the bow, as you would Bomb Arrows. R on the combined arrow splits
   it again. The arrows cannot be set on a button alone.

**How you get them:** the Hero's Shade teaches Wind Waker Link Wind Waker skills instead of
Twilight Princess's hidden skills. Lessons 2 to 7 give, in order: the Deku Leaf, the Skull
Hammer, Fire Arrows, Ice Arrows, Light Arrows and the Hurricane Spin. Each lesson gives the
item, then tests you with it. The arrow lessons need the Hero's Bow. Lessons you passed as
Twilight Princess Link (or in an older save) give their items when Wind Waker Link plays.

- **Deku Leaf:** swing it for a gust; open it in midair to glide.
- **Skull Hammer:** take it out with its button, press again to smash.
- **Hurricane Spin:** hold B to charge a spin attack, keep holding, then let go.
- **Hero's Charm:** on X or Y, its button puts it on or takes it off. While worn, the enemy
  you lock on to shows a health bar, and bosses and minibosses show a boss bar at the bottom
  of the screen.

### Magic

The Deku Leaf brings Wind Waker's magic meter (16 points), drawn under the hearts. Gusts,
gliding, magic arrows and the Hurricane Spin use magic. Once you have magic and it is not
full, some of the hearts and rupees from grass, pots and enemies drop as Wind Waker magic
jars instead; small jars give 4, large ones 8.

### Outfits and packs

- Hero's Clothes: his green tunic. Ordon Clothes: Wind Waker's casual clothes.
- Zora Armor: the Blue Tunic pack's blue tunic. Magic Armor: the red clothes of the Link
  with red clothes pack.
- Sumo: the bare chest and shorts of the Vacation Link pack.

The packs are other people's Wind Waker mods. ZeldaMix never ships them. Download them
from the pages linked in section 1 (checksums and licences are in
[CREDITS.md](../CREDITS.md)) and unzip each one into its folder under the mod's data folder:

| Pack | Folder | Effect |
| --- | --- | --- |
| Blue Tunic | `mod_data\com.zeldamix.wwlink\packs\zora\` | blue tunic with the Zora Armor |
| Link with red clothes | `mod_data\com.zeldamix.wwlink\packs\magic\` | red clothes with the Magic Armor |
| Vacation Link | `mod_data\com.zeldamix.wwlink\packs\sumo\` | bare chest and shorts in sumo |

Unzip the whole download into the folder: ZeldaMix searches it at any depth for the one
file it uses (`permanent_3d.pack` for Blue Tunic and Link with red clothes, `Link.arc` for
Vacation Link) and converts it on the next launch. Section 1 shows the folders once filled.

### Epona, the wolf and the rest

- **Epona:** stand at her side and press A at **Get on**. Riding follows Twilight Princess's
  rules (spurs, sword, items), with Wind Waker Link drawn on her.
- **The wolf:** Wolf Link is Twilight Princess's wolf, unchanged. Wind Waker Link takes part in
  the change itself, whether Midna changes you or you use Dusklight's
  **Quick Transform (R+Y)** setting.
- **Fullscreen:** F11 (Dusklight's hotkey).

### Saving

ZeldaMix keeps no save file of its own. Its state goes into your normal Twilight Princess
save, in fields Twilight Princess sets to zero on a new game and does not use in play: your
magic, the Switch Link choice, the ring page last used, the Hurricane Spin, whether the
Hero's Charm is worn, and which Wind Waker items you own.

## 5. Turning it off or uninstalling

1. Open **Mods**, select **ZeldaMix: Wind Waker Link** and press **Disable**. Restart
   Dusklight before you play on. To start once with the mod off, launch Dusklight with
   `--cvar mod.com_zeldamix_wwlink.enabled=false`.
2. To remove it, press **Uninstall** in the same place (or delete
   `mods\zeldamix_wwlink.dusk` from the data folder).
3. To remove its files too, delete `mod_data\com.zeldamix.wwlink\` in the data folder. Keep
   a copy of `packs\` first if you want to reinstall later.

**Saves made with the mod** still load without it. Twilight Princess ignores the extra values;
a Wind Waker item that was on X or Y is cleared from that button. Your Wind Waker items,
magic and choices stay in the save and are back when you turn the mod on again.

## 6. Troubleshooting

Paths are in the data folder (`data` in the download) unless they say otherwise.

- **Dusklight's log:** `%APPDATA%\TwilitRealm\Dusklight\logs\dusklight-<date>-<time>.log`,
  one file per session (Dusklight keeps its log and shader cache there even when its data
  folder is elsewhere). The mod's lines in it carry its id. In the Mods window, **Logs**
  shows them too.
- **The mod's trace:** `mod_data\com.zeldamix.wwlink\dev.log`, rewritten every launch and
  readable while the game runs.

**Nothing happens; Twilight Princess Link still plays.**
The Wind Waker HD folder is not set, or the conversion has not finished. `dev.log` shows
`Link is run by: hd files not ready`. Set the folder (section 2, step 5) and wait for
"Wind Waker Link is ready."

**"Could not read your Wind Waker HD files: Wind Waker HD files not found: ...
permanent_3d.pack is missing. Point the mod at the folder that holds code, content and
meta."**
The folder is wrong: often `content` itself, or a folder one level too high. Choose the
folder that contains `code`, `content` and `meta`. Changing the folder starts the conversion
again; no restart is needed.

**"Could not read your Wind Waker HD files: ..." with another reason.**
The whole conversion failed. The reason is in the notice and in Dusklight's log
(`HD conversion failed: ...`). Check that the dump is complete and decrypted, then pick the
folder again.

**Wind Waker Link plays, but his voices and sounds are missing.**
You most likely used a EUR dump. `wwhd_link\sound\failed.txt` says why the sounds were
skipped, and Dusklight's log warns `WW sounds: ... missing (reconvert)`. Use a USA v0 dump
and force a re-conversion (below).

**Something else looks missing (icons, the Z-target arrow, particles, magic jars).**
Parts of the conversion can fail while the rest succeeds. Look for these files in
`wwhd_link\`: `models_failed.txt`, `always\failed.txt`, `always\mpoda_failed.txt`,
`always\mpodb_failed.txt`, `icons\failed.txt`, `lkd\failed.txt`, `particle\failed.txt`,
`particle\missing.txt`. Each one names what failed and why.

**"Wind Waker Link could not be loaded: ..."**
The converted files are there but did not load. Force a re-conversion.

**How to force a re-conversion.**
Close Dusklight, delete `mod_data\com.zeldamix.wwlink\wwhd_link\` (or only its
`manifest.txt`), and start Dusklight again. Do this after you switch to a different Wind
Waker HD dump: once a conversion has succeeded, changing the folder alone does not convert
again.

**The game crashes or misbehaves right after installing.**
Check that your Dusklight is the tested commit (section 1). Start once with
`--cvar mod.com_zeldamix_wwlink.enabled=false` to confirm that Dusklight runs without the
mod, and keep Dusklight's log and `dev.log` of the failing session for the report.

## 7. Known gaps

- The Telescope, the Grappling Hook and the Hero's Charm work, but nothing in a normal
  playthrough gives them yet: only the developer switch `ZM_DEV_WWITEMS` (section 8) does.
- Magic stays at 16 points: Wind Waker's upgrade to 32 is not given in normal play.
- 15 of Wind Waker Link's rarer voice lines are silent (for example climbing out of water,
  drinking, electric shock).
- Without a USA v0 dump, Wind Waker Link has no sounds of his own.
- In canoe rides Twilight Princess Link is shown, since Wind Waker has no canoe.
- The mouse cannot reach the Switch Link button; use a controller or the keyboard.

## 8. For developers

Code style and its exceptions are in [STYLE.md](STYLE.md); old-to-new names from
the style work are in [RENAMES.tsv](RENAMES.tsv); the [README](../README.md)'s "Source layout" maps
the folders. Lab switches are environment variables named `ZM_DEV_*`, read when Dusklight
starts: for example `ZM_DEV_ITEM=all` (all Twilight Princess items), `ZM_DEV_WWITEMS=all`
(all Wind Waker items), with Dusklight's `--stage "F_SP103,0,0,-1"` (start in Ordon Village).
They change the save you play, so use a separate data folder (`--user-dir`) for lab runs.
