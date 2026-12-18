# Building and changing World 1

Players can [install the patch](../README.md#install-on-your-3ds) with only the compatible Gold game. The full conversion pipeline below is for developers. It reads local 3DS and Wii inputs.

## Inspect a module without any games

Use Python 3.9+ from the repository root. Leave Python assertions enabled. These commands do not need a game, SDK or network.

```sh
python3 -B mod.py list
python3 -B mod.py plan --preset world-one
python3 -B mod.py plan --only picker,spin --json
python3 -B mod.py plan --preset world-one --addon examples/air-brake
python3 -B tests/check.py --plan-only
python3 -B installer/test.py
python3 -B qa/check_world_one.py
```

The default [World 1 recipe](../presets/world-one.json) selects independent [modules](../modules). Each `module.json` declares dependencies, inputs, file ownership and code hooks. Use `--only` for a small combination. Use `--add` and `--without` to customize a preset. Run `plan` before compiling. It detects missing dependencies and overlapping patches. Save `--json` output outside the checkout and use `--against` to compare another selection.

The [air-brake example](../examples/air-brake) adds one callback without editing the engine. The [picker](../modules/picker) controls the touch menu, [suits](../modules/suits) handles the shared player and [blocks](../modules/blocks) manages placed rewards. Demo pickups in [starting-items](../modules/starting-items) are optional. No shipped preset enables those pickups. Building a single suit without a picker or blocks opts into the demonstration module to make the suit obtainable.

The [island renderer](../modules/grassland/README.md), [Goomba encounters](../modules/patrol-goomba/README.md), [house events](../modules/house-events/README.md) and [opening](../modules/cinema/RENDERING.md) have separate implementation notes. Other recipes support development and experiments. Only World 1 is released here.

## Full overlay

The reference build uses macOS on Apple silicon, Git, Python 3.9+, a host C++17 compiler, Node.js with npm, [Magwi 0.1.4](https://github.com/RicBent/magwi/releases/tag/v0.1.4) and the [GNU Arm 13.3.Rel1 toolchain](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads) for `arm-none-eabi`. Put the tools and binutils on PATH. Use a clean [nsmb2-headers checkout at the pinned commit](https://github.com/SMBNext/nsmb2-headers/tree/c4ad331052eb1014b6d442f5162d4e8815f0e811). The build checks the Git revision. Run `npm ci --ignore-scripts` for the locked resvg dependency if it is not already present.

Keep your extracted inputs and all build directories outside this repository. The examples below use absolute paths. Substitute your own locations.

| Variable | Local input |
| --- | --- |
| `GOLD` | Directory with the uncompressed USA digital Gold `code.bin` and `exheader.bin`. [Expected hashes](../powerups/manifests/usa-gold.json) |
| `ROMFS` | Complete extracted RomFS from that game |
| `WII` | Extracted USA Rev 2 Wii file tree with Stage, Object, WorldMap, Effect, Env, Sound including stream, MovieDemo, Layout and US/Layout. [Power-up inputs](../powerups/manifests/wii-usa-r2.json) include Layout/stockItem/stockItem.arc. |
| `HEADERS` | nsmb2-headers checkout |
| `DEST` | A new empty directory for this build. Preserve the generated assets if you want incremental builds. |

```sh
python3 -B powerups/tools/wii_inputs.py "$WII" --out "$DEST/power-input"
python3 -B mod.py build --preset world-one \
  --gold "$GOLD" --romfs "$ROMFS" --wii "$WII" \
  --headers "$HEADERS" --base "$DEST/power-input" \
  --work "$DEST/work" --out "$DEST/overlay"
python3 -B mod.py verify "$DEST/overlay"
NSMB2_POWERUPS="$PWD/powerups" python3 -B tests/check.py \
  --headers "$HEADERS" --work "$DEST/work"
```

For a split input tree use the environment variables in [framework/build.py](../framework/build.py) instead of `--wii`. The first build checks a shared conversion cache and then retains the release courses, reachable tile sets, map pages and music. The World 1 recipe omits the ending and credits movies. `verify` checks the overlay paths, hashes and every branch hook against the generated `build.json`.

For a code-only change, repeat the build command with `--prepared "$DEST/work"`, a new `--work` and a new `--out`. For a change to the graphics, music, course generators or feature selection, regenerate the assets with a clean build. The compiler generates its entry point from the selected modules. The earlier single-file player implementation in `powerups/src` is retained for reference.

## Make patches

See [the installer builder](../installer/README.md) for the local CXI input, two independent verification paths and the file layout. Never commit a game, extracted resource tree, code binary, emulator state, private log or personal save. When sharing a build, use patch files. The [test report](../qa/WORLD_ONE.md) explains what was exercised and where hardware testing is still needed.
