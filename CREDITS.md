# Credits

## Packs (not included)

ZeldaMix never ships game files or other people's mods. These packs are read from your own
download: the Blue Tunic and Link with red clothes are part of the setup, Vacation Link and Dusklight
HD are optional. Put each one, unzipped, in ZeldaMix's mod data folder under `packs/`, in the
folder named below (it may sit at any depth inside it).
ZeldaMix converts it on the next launch.

The setup guide lists all of them with their folders: [docs/SETUP.md](docs/SETUP.md),
"Required tunic packs" and "Optional add-ons".

### Blue Tunic (Wind Waker Link's Zora Armor)

- **Mod:** [Blue Tunic](https://gamebanana.com/mods/523301) for The Legend of Zelda: The Wind Waker HD
- **Author:** rs9f (texture change)
- **License:** [CC BY-NC-ND 4.0](https://creativecommons.org/licenses/by-nc-nd/4.0/)
- **Use in ZeldaMix:** while Twilight Princess's Zora Armor is worn, Wind Waker Link wears this blue tunic.
- **Install:** download `blue_tunic_427bb.zip` (MD5 `6c47bcb9a1f1b9b29df4d0787a417d83`) and unzip it into
  `packs/zora/`.

### Link with red clothes (Wind Waker Link's Magic Armor)

- **Mod:** [Link with red clothes](https://gamebanana.com/mods/248071) for The Legend of Zelda: The Wind
  Waker HD
- **Author:** Fangal_Airbag (texturer)
- **License:** [CC BY-NC-ND 4.0](https://creativecommons.org/licenses/by-nc-nd/4.0/)
- **Use in ZeldaMix:** while Twilight Princess's Magic Armor is worn, Wind Waker Link wears these red
  clothes.
- **Install:** download `red_link_b864a.zip` (MD5 `cac57d83b15abbe06040a163e1ac4f29`) and unzip it into
  `packs/magic/`.

### Vacation Link (Wind Waker Link's sumo outfit)

- **Mod:** [Vacation Link](https://gamebanana.com/mods/250751), a custom player model for The Legend of
  Zelda: The Wind Waker (GameCube)
- **Author:** BigSharkZ
- **License:** [CC BY-NC-ND 4.0](https://creativecommons.org/licenses/by-nc-nd/4.0/)
- **Use in ZeldaMix:** only its casual look's bare chest, arms and blue shorts (its `cl.bdl` body and
  `linktexbci4` texture): while Twilight Princess dresses Link for sumo (Bo's matches), Wind Waker Link
  wears them. Nothing else from the mod is used.
- **Install:** download `vacation_link.zip` (MD5 `e0612ad37be3e2ecdcfacf51319dd964`) and unzip it into
  `packs/sumo/` (ZeldaMix looks for its `Link.arc`). Without it, Link wrestles in his own clothes.

### Dusklight HD (texture pack for Dusklight)

- **Mod:** [Dusklight HD](https://gamebanana.com/mods/722358), HD textures for The Legend of Zelda:
  Twilight Princess in Dusklight
- **Author:** TIREDnONFIRE
- **License:** [CC BY-NC-ND 4.0](https://creativecommons.org/licenses/by-nc-nd/4.0/)
- **Use in ZeldaMix:** none of its files are read or converted by ZeldaMix. It is an optional add-on
  for Dusklight itself, tested alongside ZeldaMix (version 1.50); it does not change Wind Waker Link.
- **Install:** unpack it into `texture_replacements/` in Dusklight's data folder, without its folder
  `6 - Inactive Alt Textures`.

## Upstream projects & tools

- **Dusklight** — native PC port of *The Legend of Zelda: Twilight Princess* and its C++ native mod SDK
  (function hooks, UI/config/host services, and `add_mod` build integration) that hosts ZeldaMix.
- **[`zeldaret/tww`](https://github.com/zeldaret/tww)** — *The Legend of Zelda: The Wind Waker* decompilation
  ([CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/), commit `342d447b6b6b3bafe7a0dc42d6b1e36b2de172e0`).
  Wind Waker Link's player code (`daPy_lk_c`), weapon/item actors, and JParticle sources are vendored in
  `mod/third_party/tww/` and adapted to compile against Dusklight's engine headers.
- **[`zeldaret/tp`](https://github.com/zeldaret/tp)** — *The Legend of Zelda: Twilight Princess* decompilation,
  whose engine structures and headers underpin Dusklight and ZeldaMix's Twilight Princess integration layer.
- **[`{fmt}`](https://github.com/fmtlib/fmt)** — string formatting library provided through Dusklight's mod SDK
  (`FEATURES game fmt`).
- **AMD R600/R700 `addrlib` (public algorithm)** — reference for Wii U GX2 surface untiling in
  `mod/src/wwhd_converter/gx2_texture.cc`.
