# ZeldaMix: Wind Waker Link in Twilight Princess

ZeldaMix is a native C++ mod for Dusklight that lets you play *The Legend of Zelda: Twilight Princess* as Wind Waker Link — running `zeldaret/tww`'s `daPy_lk_c` player code alongside your own *The Legend of Zelda: The Wind Waker HD* assets converted on first launch.

ZeldaMix never ships game files, ROMs, or third-party mods. All models, animations, textures, particles, icons, and sounds are converted locally from your own legally obtained game dumps.

## Highlights

- **Wind Waker movement & combat:** `zeldaret/tww` player movement, turn lean, sword combos, spin attacks, Wind Waker parry (against Twilight Princess enemies and the Ganondorf sword duel), shield guard/clang marks, and Wind Waker death animations.
- **HD model, scene lighting & expressions:** Toon-shaded Wind Waker HD Link (`cl`) and equipment lit by Twilight Princess's scene lights, room lights, lantern, and ambient; eye/brow/mouth texture-pattern expressions across gameplay, cutscenes, and sumo; Hero's Shade lessons 2–7 adapted for Wind Waker Link.
- **Items, magic & equipment:** Wind Waker item ring with Wind Waker HD icons and item descriptions (Deku Leaf, Skull Hammer, Fire/Ice/Light Arrows, Telescope, Grappling Hook, Hero's Charm with boss HP bar), Wind Waker magic meter and magic jars, plus Twilight Princess gear (Clawshot including underwater/actor hanging, Ball and Chain, Spinner, Dominion Rod, Slingshot, Lantern, Wooden Sword, Ordon and Wooden Shields with TP burn rules, empty bottle swings, Iron Boots).
- **Outfits, world interactions & bosses:** Zora Armor swimming and bed-height handling, Magic Armor, sumo wrestling, electric shock damage, quicksand/lava/freeze/fire, Epona riding/herding/jousting/wagon escort, Wolf Link handoffs, and boss/miniboss compatibility through the endgame.
- **Camera & audio:** Wind Waker Z-target arrow, tuned lock-on camera with wall and screen-edge handling, and Wind Waker Link voices, sound effects, battle music, and item-get fanfares via JAudio.

## Requirements

- **Dusklight** v2.0.3 (with its C++ mod SDK)
- **The Legend of Zelda: Twilight Princess (USA)** GameCube dump (`.rvz` / `.iso`) for Dusklight
- **The Legend of Zelda: The Wind Waker HD (Wii U, USA v0)** extracted dump (folder containing `code/`, `content/`, and `meta/`)
  - **Region note (USA v0 vs. EUR):** Models, animations, textures, particles, and 2D item packs are read from `content/Common/Pack/permanent_3d.pack`, `content/Common/Pack/permanent_2d_*.pack`, `content/Common/Particle/Particle.szs`, and `content/Common/ProgramTexture/ProgramTexture.szs`. However, Wind Waker's JAudio sound banks (voices, SFX, battle music, fanfares) are currently read from `content/Cafe/US/AudioRes/JAudioRes`. A **USA v0** dump is therefore required for full Wind Waker audio; on a EUR dump, visual assets convert normally while audio conversion is skipped (`sound/failed.txt`).
- **Build toolchain (to build from source):** CMake 3.25+, Ninja, C++20 compiler (MSVC or `clang-cl` on Windows), and a built Dusklight checkout providing `dusklight_imports.lib`.

## Building from Source

The mod lives in `mod/` (`mod/CMakeLists.txt`) and builds against Dusklight's `sdk/` using `add_mod(zeldamix_wwlink ...)`. `zeldaret/tww`'s player sources are already vendored in `mod/ww/tww/`.

```powershell
cmake -S mod -B build -G Ninja `
  -DDUSK_DIR=/path/to/dusklight `
  -DDUSK_GAME_EXE=/path/to/dusklight/build/windows-msvc-relwithdebinfo/dusklight_imports.lib
cmake --build build
```

For asset-converter development without launching Dusklight, a standalone CLI harness is also provided in `tools/convert_cli/`:

```powershell
cmake -S tools/convert_cli -B build-convert -G Ninja
cmake --build build-convert
```

## Installation & First Launch

1. Copy the built mod package into Dusklight's mods directory and launch Dusklight.
2. Open Dusklight's **Mods** menu and enable **ZeldaMix: Wind Waker Link** (`com.zeldamix.wwlink`).
3. In the mod's settings panel, set **Wind Waker HD folder (code, content, meta)** (`wwhdGameDir`) to your extracted Wind Waker HD (USA v0) folder.
4. On first launch (and whenever the converter version or optional packs change), ZeldaMix converts the required Wind Waker HD assets in the background into `<Dusklight mod data>/wwhd_link/`.

## Optional Packs

ZeldaMix supports optional community-made tunic and sumo packs (Blue Tunic for Zora Armor, Link with red clothes for Magic Armor, and Vacation Link for sumo wrestling). None of these packs are bundled with ZeldaMix — download them yourself and unzip each into `<Dusklight mod data>/packs/<zora|magic|sumo>/`, and ZeldaMix will convert them on the next launch.

See [CREDITS.md](CREDITS.md) for pack links, checksums, licenses, and upstream project attributions.

## Code Style

ZeldaMix's own C++ and Python follow the Google style guides. The exceptions, the lint settings, and how to check a change are in [docs/STYLE.md](docs/STYLE.md); names and files renamed by the style work are listed in [docs/RENAMES.tsv](docs/RENAMES.tsv).

## License

No license is set for ZeldaMix's own code (all rights reserved).
