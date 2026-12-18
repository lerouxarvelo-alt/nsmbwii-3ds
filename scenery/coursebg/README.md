# Optional course scenery

This component adapts locally supplied Wii stage scenery to Gold's native 3DS
background models. It projects textured source meshes into the existing depth
layers, keeps separate stereo images, and preserves the native material and
animation data. A single ARM call restores the environment type used for snow,
embers and underwater effects.

## Build from local sources

Set the project's normal environment before importing the builder. It needs
Python 3.9 or later, a C++17 host compiler, and the existing scenery, tiles,
course and power-up source modules. All paths should be absolute.

| Variable | Value |
| --- | --- |
| `NSMBW_OBJECT` | Wii Object directory with the 18 names in `archives.txt` |
| `NSMB2_ROMFS` | Unmodified USA Gold RomFS with Model/Distant_View |
| `NSMB2_POWERUPS` | Power-up source root with tools/wii_mesh.py |
| `NSMB_DUAL_OUT` | Generated build and scratch root |

This Python example runs from the project root. The same environment must be
used for the course build that follows.

```python
import os
from pathlib import Path
import subprocess
import sys

component = Path("scenery/coursebg")
for script in ("backdrops.py", "test_backdrops.py"):
    subprocess.run([sys.executable, str(component / script)], check=True)

model_dir = (Path(os.environ["NSMB_DUAL_OUT"]) / "scenery" / "coursebg" /
             "romfs" / "Model" / "Distant_View")
os.environ["NSMB_DUAL_BACKDROPS"] = str(model_dir)
```

The kit must also copy `Weather.hpp` into the ARM source tree and include it once
after `Campaign.hpp`. Install the nine generated `dv_W*.bcres` files under
`romfs/Model/Distant_View` alongside the matching translated course files.
The original Gold model names are reserved. The module refuses to overwrite
one. Keep the private source and all generated game data out of source control.

For the original scenery, unset `NSMB_DUAL_BACKDROPS`, omit the optional
header, and rebuild the translated courses. Avoid mixing courses that reference
the new model names with an installation missing those files.

## Scope

| Alias | Gold model | Wii scene | Adaptation |
| --- | --- | --- | --- |
| WGrass | Nohara | 0102 | Dotted hills, field banks, flowers and high clouds |
| WCave | Chika | 0302 | Granite, columns and distant rock behind native light shafts |
| WCoral | Suichu | 0502 and 4D02 | Both coral formations, underwater skyline and surface |
| WBeach | Kaigan | 1002 | Palm islands, treeline and clouds |
| WRok | Gake | 0A02 | Rock spire and drifting cloud |
| WSnowTop | Setsugen | 0702 | Snow firs, checkered hills and clouds |
| WFirePeaks | Kazan_soto | 0C02 | Glowing crater, cone and distant cliffs |
| WDunes | Sabaku | 0402 | Sand bands, cacti, pyramid and clouds |
| WGrove | Jungle | 0602 | Canopy, leaves, low plants and forest haze |

The course selector uses the source scene pair and the preselected Gold
model to limit substitutions. In 1-1 it follows the 0102 scenery without the
castle, while the castle scene at 1-40 stays intact. The partially submerged
4D02 scene shares the 0502 reef below Gold's waterline. The conversion keeps
Gold's parallax and surface motion. Lighting and projections are approximations.
The native cave cutouts and fir trunks remain in place so that the overlapping
layers still line up.

## Checks

`test_backdrops.py` verifies the 18 inputs, nine weather mappings, 64 changed
texture pages, source-equivalent file lengths, texture dimensions, and every
byte outside the renamed model and image data. It compiles the small
`weather_test.cpp` host test under the configured scratch root.

For USA Gold the environment call in `CourseBgInfoMgr::loadCourseBg` is at
`0x001C7C1C`. The expected word is `0xEB0A7EC3`, a call to
`BufferedSafeStringBase<char>::format` at `0x00467730`. The hook translates
only an exact campaign alias for this lookup. The normal model loader retains
the alias to open the generated file. Other regions need independently checked
addresses.

For a runtime check, cold boot 1-1, enter the 1-2 cave and swim through 1-4.
Verify the camera layers as Mario moves. Check 2-1, 3-1, 4-1, 5-1, 6-1 and
8-1, especially falling snow and drifting embers. Physical hardware and the
stereoscopic slider need separate visual testing.
