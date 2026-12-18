# Course conversion

This module builds native Gold course archives from extracted Wii levels. The source package contains Python code, documentation and synthetic tests. You supply the game data locally. Keep the generated archives, tile packs, reports, screenshots, and saves outside the source package.

## Inputs

Use Python 3.9 or later. Keep the sibling `sprites` and `tiles` modules in the same parent folder as `course`. The course converter and its synthetic tests use the Python standard library. Building tile textures and the game executable has separate dependencies described by those modules.

| Variable | Directory |
| --- | --- |
| `NSMBW_STAGE` | Extracted Wii Stage directory, containing the uncompressed `NN-NN.arc` U8 files and the matching `Texture` directory |
| `NSMB2_ROMFS` | Extracted USA Gold RomFS, including the original `Course` and `Unit` directories. An available `Model/Distant_View` directory enables extra background model checks |
| `NSMB_DUAL_BACKDROPS` | Optional directory containing generated `dv_*.bcres` replacements. Original Gold scenery is used when a replacement is unavailable |
| `NSMB_DUAL_OUT` | Local build root. The course output goes into its `course` subdirectory. The `--out` option selects a specific directory instead |

The converter reads the archives directly. Point the variables at the extracted directories, not a disc image. Preserve the full matching Texture directory, even when building one stage, because the tile packer assigns numbers from its sorted file list.

Run these commands in the directory containing `course`, `tiles`, and `sprites`, adjusting the three local paths.

```sh
export NSMBW_STAGE="$HOME/game-input/wii/Stage"
export NSMB2_ROMFS="$HOME/game-input/gold/romfs"
export NSMB_DUAL_OUT="$HOME/game-build"
python3 -B course/test_course.py
python3 -B course/build.py --check
python3 -B course/build.py
python3 -B course/verify.py --full
```

For a short edit cycle, generate one or two private levels in a separate directory. A partial build writes reports for the selected levels only.

```sh
python3 -B course/build.py --out "$NSMB_DUAL_OUT/preview" 01-01 03-04
python3 -B course/verify.py "$NSMB_DUAL_OUT/preview"
```

The root build combines these archives with the matching generated Unit files and the campaign code. The courses alone depend on those assets and hooks. The converter does not write to the extracted games or to an installed title.

## Files produced

| File | Use |
| --- | --- |
| `NN-NN.sarc` | A course keyed by the original Wii world and internal stage number. The root builder assigns its in-game path |
| `X03-04.sarc`, `X03-05.sarc` | Switch-on variants with solid red blocks. The base archives use non-solid outlines |
| `report.json` | Details by world, area, zone, entrance, sprite, and tile set after all edits |
| `backgrounds.csv` | Source environment IDs, selected Gold models, parallax, offsets and music IDs |
| `ambushes.csv` | Native area, zone, event, spawn, ring, exit pipe and all eight red coin coordinates in each arena |
| `bosses.csv` | Battle donor room, target room, preferred native slot when applicable, and encounter |

## Scope and differences

The retail source set contains 77 ordinary stages, towers, castles, ghost houses and airships across nine worlds. It also contains five Coin Battle layouts, six cannon stages, 32 houses, 24 ambushes and three title, credits or castle scenes. Producing an archive for a scene does not make that scene a selectable level. The map layer chooses which stages are exposed.

* The course data uses a 16-unit tile in both games. The converter preserves room geometry, link IDs, timers, Star Coin IDs and alternate poles where the native formats allow it. The progress display follows a representative route and may skip short detours.
* Each zone gets a Gold distant-view model selected from the Wii scenery, weather, music and environment. When `NSMB_DUAL_BACKDROPS` points to generated models, matching foreground and background pairs can select those models with the same camera offsets and parallax. The audit records the final choice.
* Some Wii-only mechanisms need a fixed pipe, landing or adjusted entrance direction in Gold. The area report lists those changes in `transferAdjustments`. A linked room in the report still needs an in-game check for timing, enemy interference and collision.
* The eight castles use the corresponding Gold Koopaling or Bowser fights. The last castle combines the approach and a separate lobby zone, reserving two areas for Bowser. Towers and airships use Gold Reznor fights. Four superseded Wii airship script rooms remain unlinked and show up in the route audit.
* A Wii house foyer leads to a native prize room. Star houses contain a chest. Ambush arenas use a red ring and eight red coins with a right-side exit pipe to a short goal room. The map and events modules decide which challenge rewards to grant. Cannon approaches lead to a native sprint. Coin Battle layouts are adapted for the local campaign.
* Enemy conversions, physical platforms and rewards depend on the sibling adapters. A successful graph audit cannot determine whether every jump, trigger, cutscene or reward behaves as in the original.

## Validation

The synthetic tests cover U8 and SARC integrity, endianness, padding, sentinel fields, native room links and an unreachable collectible. They run without local games. `build.py --check` converts the actual input in memory. During each conversion it verifies round trips, required actor resources, zone assignments, camera references and path bounds.

`verify.py` reads the final files back from disk. It checks that referenced tile banks exist, room destinations resolve, all three Star Coin IDs are represented in each main level, and switch variants preserve entry, coin and pole IDs. With `--full`, it expects 147 archives and two switch variants, including 58 ordinary and 14 alternate poles across the main stages. Use a fresh output directory when checking an entire set.

For gameplay testing, use a separate emulator profile or console backup. Test the regular start, checkpoint return, both directions of each pipe, relevant switch state, boss access, goal animation and return to the map. A developer start near a goal can confirm the local trigger. A regular-entry playthrough is needed to check traversal and progression.

## Format references

Record sizes and section order were checked against the local inputs and the open-source level editors [Reggie Updated](https://github.com/NSMBW-Community/Reggie-Updated) and [CoinKiller](https://github.com/ExplosBlue/CoinKiller). See [INTERFACE.md](INTERFACE.md) for the shared adapter contract.
