# Overworld event sprites

The event builder samples the local Wii models and their CHR0 animations. It uses the existing map renderer and the player's host C++ rasterizer. It does not require a second GPU texture. The two 256 × 512 player sheets each have room for the same event art after their 108 player cells.

## Build and verify

Use the environment in the parent scenery README. Set `TWIN_MAP_PROPS` to `1` for all map render and variant jobs to leave the airships out of the baked world maps. The default renderer still produces complete static maps. The input WorldMap folder needs `CS_W1.arc` through `CS_W8.arc`, `cobCourse.arc`, `cobSurrender.arc`, `cobKoopaShip.arc`, `cobCastle.arc`, and `cobToride.arc`. For the full terrain pass, keep the world map files in place, including `cobDokanRoute.arc`, `cobSandpillar.arc`, and `cobfirepillar.arc`.

These calls can run from the source root in a Python process on any supported host.

```python
import os
import subprocess
import sys

env = dict(os.environ, TWIN_MAP_PROPS='1')
for script in ('render.py', 'variants.py', 'mapchips/props.py', 'mapchips/test_props.py'):
    subprocess.run([sys.executable, 'scenery/' + script], env=env, check=True)
```

Run the UI packer with event sprites enabled as well. Keep `NSMB_DUAL_OUT` consistent across steps. The builder writes `scenery/events/Props.png`, `Props@2x.png` and `Props.json` below that output directory. The larger PNG is for inspection. Do not distribute generated art.

## Packing and playback

Alpha-composite the 256 × 96 PNG at (0, 416) on both player textures. The first four 32 × 32 cells in this patch are transparent so the last player frames survive. Each event rectangle has a one-pixel transparent gutter. JSON source coordinates are absolute in the final player atlas.

| Clip | Use |
| --- | --- |
| `raise` | Play the four rising poses over the first 30 source frames and then switch to the existing waving flag. Both clips have the same (5, 27) pivot. |
| `ship` | Cycle four floating poses over the projected airship positions in worlds 4, 6 and 8. |
| `tower`, `castle` | Animate door opening at course entry. Only moving portions have an opaque mask. Close by reversing the order. The last castle has different geometry and uses its regular baked entrance. |
| `point` | The two marker poses use the bright phase of the open red and cleared blue CLR0 colours. |

Use `positions[world][clip]` as the destination rectangle in map pixels before scrolling. The World 8 bridge uses the existing closed bridge crop. When the planks lift, reduce the height of both source and destination rectangles at each `bridge.landings` tick. Keep the original top edge. Each entry gives a projected plank centre for a sparkle, plus the remaining cover height. The crop approximates vertical motion by revealing each plank when it reaches the path.

The map renderer uses the two Wii path landings to position the desert sand pillars, aligns five green pipe sections with the World 6 sockets and path ends, and adds three volcanic jets. The World 5 bramble animation has mutually exclusive route states and remains omitted. The renderer samples secondary textures for wave detail, volcanic colours and the World 9 aurora. The camera and path projection stay fixed.

The test checks all 18 cells at both resolutions, player isolation, transparent gutters, distinct poses, marker colours, all 18 map placements, 11 terrain anchors, and the 16 bridge timings. When variants are available it also compares the crop metadata. Runtime pane order, texture filtering and gameplay timing need separate validation.
