# Native terrain and block rewards

The converter retains the Wii object coordinates and shape commands. It emits native Gold Unit archives with 3DS collision records and ETC1A4 texture data. Shared items and pipes use native Gold objects in slot zero. The three remaining slots use unique `M_WC`, `S1_WC` and `S2_WC` names to keep the base game intact.

## Inputs

Use Python 3.9 or newer and a C++17 host compiler. Set these absolute paths before importing the modules.

| Variable | Directory |
| --- | --- |
| `NSMBW_STAGE` | Extracted Wii `Stage` folder including every numbered course and the complete `Texture` folder |
| `NSMB2_ROMFS` | USA Gold RomFS containing `Unit`, `Course` and `Model/Distant_View` |
| `NSMB2_POWERUPS` | Power-ups source repository with `src/Reserve.hpp` and `src/SuitCore.hpp` |
| `NSMB_DUAL_OUT` | Private output root outside the source tree |
| `CXX`, `SDKROOT` | Optional host compiler command and macOS SDK path |

## Build and verify

From the campaign root, run the following commands.

```sh
python3 tiles/tilepacks.py
python3 tiles/rewards.py
python3 tiles/verify.py --rewards
```

The first command generates `$NSMB_DUAL_OUT/tiles/trial/romfs/Unit/*.sarc`. The second builds the courses in memory and checks that every fixed reward has a matching native carrier in the final layer. It writes `$NSMB_DUAL_OUT/tiles/RewardTable.hpp`. The verifier repeats generation and runs the host reward tests in a temporary directory. Run `python3 tiles/verify.py` alone to test terrain. The optional `--tiles-only` mode on `rewards.py` writes a separate raw-source audit and omits converted sprite rewards.

The verifier checks the native SARC hashes, texture alignment, CTPK header, object commands, tile behavior records, switch variants, alpha cutouts, layer sizes, object references, tile bounds and page counts. It reports archive sizes for estimating loaded data. The size estimates exclude runtime structures and decompressed working memory.

## Integration

- `tiles.convert(stage, area, blocks, layers, ctx)` returns four Unit names and a dictionary of complete native background layers. Course and sprite conversion can append native objects through the shared context.
- `tiles.build_units(destination_romfs)` writes a separate `Unit` folder below the chosen output. Generate the courses and Unit files from the same Wii texture listing. Their short names depend on that sorted listing.
- `tilepacks.py` appends static decorations, localized lava, ice platforms, one-cell ice cubes, silver and dark blocks, top-only platforms and switch states after the original terrain objects. `bake.cpp` downsamples each tile independently and packs the ETC1A4 data.
- Include `Rewards.hpp` and generated `RewardTable.hpp` together in the private native build after the power-up reserve state and campaign helpers are available. The targeted call at `0x0029358C` applies to USA Gold. Check the executable revision before applying hooks.

The native item manager still decides whether small players receive a mushroom. After that decision, eligible Flower actors get a temporary form ticket by ID. The lookup requires the active campaign level key, zero-based area and precise source block center. Existing reserve contents stay intact. The static lookup cannot identify arbitrary moving drops. Donor battle rooms are excluded from the table.

## Source package

Keep the Python modules, `bake.cpp`, `reward_host.cpp`, `Rewards.hpp` and this guide. Leave the generated reward table, game archives, image previews, native executables and caches in the private output directory.
