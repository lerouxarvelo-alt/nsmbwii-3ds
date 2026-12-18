# Map rendering

These tools bake world backgrounds, world-state changes, player animation and encounter sheets for the top screen. The renderer uses the local Wii models and motion data. The native game can draw the result with texture copies and a small amount of sprite animation.

## Inputs

Use Python 3.9 or newer and a C++17 host compiler. The Python code uses the standard library plus the campaign and power-up source trees. Set absolute paths before running anything.

| Variable | Directory |
| --- | --- |
| `NSMBW_WORLD_MAP` | Extracted Wii `WorldMap` directory, including `RouteInfo.arc`, `CS_W*.arc`, palms and the `cob*.arc` models |
| `NSMBW_OBJECT` | Extracted Wii `Object` directory |
| `NSMB2_POWERUPS` | Power-ups repository with `tools/wii_mesh.py` and `tools/motion.py` |
| `NSMB_DUAL_OUT` | Generated files and intermediate data. Use a private directory outside the checkout. |
| `CXX` | Optional host C++ compiler and flags |
| `SDKROOT` | Optional macOS SDK path for the host compiler |

For the player, keep `Mario.arc`, `P_rcha.arc` and optionally `Luigi.arc`. The encounters use `kuribo.arc`, `bros.arc`, `pukupuku.arc`, `pakkun_walk.arc`, `killer.arc`, `jugem.arc` and `bubble.arc`. Leave the archives intact. Keep local game archives, rendered artwork, generated coordinates, caches and compiled helpers out of the source package.

## Build and test

Run from the campaign root.

```sh
python3 scenery/projection.py
python3 scenery/render.py
python3 scenery/variants.py
python3 scenery/player/atlas.py
python3 scenery/events.py
python3 scenery/verify.py
```

To add Luigi, run `python3 scenery/player/atlas.py --actor Luigi` followed by `python3 scenery/verify.py --luigi`. To iterate on one world, use `python3 scenery/render.py 1`. The optional `--cached` argument reuses the packed scene and is useful for changes to the C++ renderer alone. Rebuild without it after editing source models, camera parameters or Python code.

## Files and coordinate conventions

All generated files below are relative to `$NSMB_DUAL_OUT/scenery`. The renderer uses the map's top-left pixel as the origin. Coordinates increase to the right and downward. PNGs marked `@2x` are high-resolution inspection renders. Use the base-size images for the 3DS.

| Path | Purpose |
| --- | --- |
| `out/W1.png` through `out/W9.png` | RGB backgrounds with paths, scenery and buildings |
| `out/W*.json` | Projected map points, landmarks, per-part points and image dimensions |
| `variants/patches.json` | Aligned crop windows for the World 3 switch and World 8 bridge |
| `variants/*-patch.png` | RGB replacement windows, with matching restoration crops |
| `player/out/atlas.json` | Mario atlas coordinates, animation indices and measured frame bounds |
| `player/out/Mario_*.png` | Six RGBA sheets for small, super, fire, ice, penguin and propeller forms |
| `events/events.json` | Patrol groups, crossing positions, clear flag anchors and ambient effect types |
| `events/W*.png` | Per-world RGBA enemy, surrender flag and ambient effect sheets |

Use the `W3off` patch to hide active red blocks before the global switch. The `W8broken` patch changes the bridge and its surrounding mountain. The smaller `W8bridgeOnly` patch changes the bridge alone. Both options apply to the same source image. Avoid stacking them.

The 256×256 player sheet holds 36 cells. The visible 40×40 cell starts at `(3 + column * 42, 3 + row * 42)`, with six columns and a foot anchor at `(20,36)`. Use base frames 0, 12 or 24 for front, right or back. Mirror the right-facing cell to walk left. Add 0–1 for idle, 2–9 to cycle through walking, or 10–11 for jump. The game controls translation and jump height.

The 128×128 encounter sheet has four columns. Crop 30×30 cells starting at `(1 + column * 32, 1 + row * 32)`. The enemy uses frames 0–7 anchored at `(15,27)`. Frames 8–11 are a waving surrender flag anchored at `(5,27)`. Frames 12–15 are ambient particles anchored at `(15,15)`. Use straight alpha. World 9 has no ambush courses, so its enemy cells are transparent.

## What the tests cover

The verifier checks image dimensions, checksums, point coverage, variant reconstruction, atlas padding, occupied frames, anchors and patrol bounds. The projection uses authored node transforms with hand-fit framing for the smaller display. The renderer samples the first diffuse layer and approximates Wii lighting, water, shadows and some material effects. Player and enemy motion uses selected poses and looping samples. The original route markers determine enemy groups. Native activation gates, projectile paths and timing remain gameplay choices. A static pass cannot establish visual quality or timing on hardware.
