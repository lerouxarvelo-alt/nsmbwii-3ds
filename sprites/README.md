# Wii actor and mount adapters for USA Gold

These modules extend the single-player 3DS campaign build. Run them against your own extracted Wii USA revision 2 files and matching NSMB2 USA Gold RomFS. Keep the original inputs separate from build outputs. Python 3.9 or newer is sufficient for generation. The tests also use a C++17 host compiler. Building the final 3DS program uses the parent project's ARM and Magwi setup.

## Build locally

Set the following variables in the shell that runs your campaign builder.

| Variable | Folder or file |
| --- | --- |
| `NSMBW_STAGE` | Extracted Wii Stage folder with the original stage archives |
| `NSMBW_OBJECT` | Extracted Wii Object folder containing `Yoshi.arc`, `Y_rcha.arc`, `Y_TexGreen.arc`, `I_yoshi_egg.arc`, `fruit.arc`, `P_rcha.arc`, `sandpillar.arc` and `env_wind.arc` |
| `NSMBW_SOUND` | Optional path to `wii_mj2d_sound.brsar`. The default is the sibling Sound folder beside Object |
| `NSMB2_ROMFS` | Original 3DS RomFS, including `Model/Item/I_fireflower.bcres` and `Sound/BigRedSound.bcsar` |
| `NSMB2_POWERUPS` | Source checkout of the base power-ups project, including its `src` and `tools` folders |
| `NSMB_DUAL_OUT` | Private output directory. Set it outside the source tree to keep generated game data out of commits |

Run from the campaign project root.

```sh
python3 -B sprites/audit.py
python3 -B sprites/terrain.py
python3 -B sprites/rider_assets.py
python3 -B sprites/geyser_assets.py
python3 -B sprites/storm_assets.py
python3 -B sprites/bubble_assets.py
python3 -B sprites/flying_assets.py
python3 -B sprites/rider_audio.py
python3 -B sprites/check.py
```

The final command rebuilds the mount assets, generates the base carry tables in scratch, and runs placement, movement, simulation, pose, audio and installation checks. Add `--preview` to render an orthographic pose sheet using the local `Mario.arc`. To run only terrain checks, use `--terrain-only`. Set `CXX` to select another host compiler.

## Integrate in a campaign builder

The course packer calls `sprites.py` once per room. Its entry point is `convert(stage, area, blocks, layers, ctx)`. The stage is a string such as `01-03`, and area numbering starts at one. It takes the fourteen Wii sections and raw background layers from `course/wii.py`. The return value holds 24-byte Gold sprite records. The caller sorts the records, writes the terminator and builds the load list. Use the updated entrance dictionaries, native foreground layer and path sections after conversion. The converter also fills `ctx["sprite_rewards"]` when a Wii block needs a custom drop and records per-room counts in `ctx["stats"]["sprites"]`.

### Rails and bone trains

Gold rail lifts can drop through gaps between the original track cells. In those rooms `linked_rail` in `sprites.py` emits a path-controlled Gold lift along the Wii pivots. `Convert.lift` takes path vertices in game pixels, a width in tiles and a speed. Set `hold` for a one-way ride that waits at the end or `auto` to start movement before boarding.

World 8-7 uses Gold's own bone-train parts. `spines.py` stores bends in tile units, measured at the rear coupler. Each train gets its own path, movement link and activation event. Gold retains active events across a pipe, so reusing a first-room event in the second room would send a train away before the player could board. The ride follows the original height changes, with some curves widened to clear Gold's fixed-width car. Run `python3 -B audit.py` with the Wii Stage folder configured to check each train's path, unique activation and three linked segments.

### Terrain and rider hooks

For terrain, copy `WiiTerrain.hpp` and the generated `WiiSlopes.hpp` into the native build's source folder. Include `WiiTerrain.hpp` after `Campaign.hpp` and call `wii_terrain::apply(p,now)` just after the player's contact sample in `iceFrame`. The `campaign::levelKey()` function returns zero in the 3DS campaign or the one-based Wii world and stage in the high and low bytes. Use Gold's zero-based `StageInfo::area` for matching the current room.

For the mount, first finish the campaign and reward edits to a **disposable** native source tree. The tree must include `NSMB2.cpp`, `Rewards.hpp`, the base generated includes and the campaign hooks. To add the mount to a deploy script, insert this step before compiling that tree.

```python
from pathlib import Path
import os
from sprites import rider_install

private = Path(os.environ["NSMB_DUAL_OUT"])
rider_install.apply(
    source=target,                # native source build directory
    romfs=DEST / "romfs",        # mod overlay, separate from the input RomFS
    generated=private / "rider_build",
)
```

Alternatively, run `python3 -B sprites/rider_install.py SOURCE_BUILD MOD_ROMFS`. The installer inserts the hooks exactly once and rejects missing or ambiguous anchors. It stages the private model and sound archive with the source. Run this step after any base sound copy. Never mix the generated sound ID header with an older archive. A fresh boot is required after changing the native build because earlier emulator states hold the previous code.

## Gameplay

* The mount comes from its original egg blocks. Jump down onto the saddle. Use Run to reach with the tongue. Hold Down for a low reach. A second press spits held enemies.
* Eat berries by touching them while mounted or catching them with the tongue. Each set of five releases a reward egg.
* Hold Jump near the top of a jump to flutter. Release and press again after recovery. Use either shoulder button to dismount. An ordinary hit throws the rider off and the mount runs away.
* A mounted player keeps the selected suit. Dismount to use its special move again. Entering water dismounts the rider.
* On supported tilting girders, Up lifts the right end and Down lowers it. The controller also retains the platform's native weight response.

## Extension points and limits

`WiiRider.hpp` owns deterministic movement and tongue state. A small World interface supplies surface probes, actor capture, score, audio and cleanup. The standalone test provides a second implementation. `WiiRiderGame.hpp` connects the interface to Gold through real actor IDs and collision lists. `WiiRiderPose.hpp` evaluates the original paired tracks. `WiiRiderModel.hpp` updates the model stream after Gold's graphics fence. One green mount is supported at a time. A held Koopa is thrown as the captured actor. The rider still uses Gold's normal player collision box. The optional music module can enable the supplied Wii drum stems while mounted. Multiplayer and additional Yoshi colors are outside the current implementation.

Native equivalents and custom terrain handle many Wii mechanisms. A rolling hill uses a collision surface with directional drift, while the terrain mesh and pipe positions remain fixed. Some enemy types, moving props and special rooms use Gold substitutes. Unsupported and decorative source IDs are counted separately. Running the structural audit cannot establish that every room is completable on a physical console.

## Evidence and packaging

Actor fields were checked against [Reggie-Next](https://github.com/NSMBW-Community/Reggie-Next/blob/master/reggiedata/spritedata.xml), [CoinKiller](https://github.com/ExplosBlue/CoinKiller/blob/master/coinkiller_data/spritedata.xml) and the supplied course files. Rider positioning and jump behavior were checked against [the Wii player routines](https://github.com/NSMBW-Community/NSMBW-Decomp/blob/master/source/dol/bases/d_a_player.cpp), [the base jump speed](https://github.com/NSMBW-Community/NSMBW-Decomp/blob/master/source/dol/bases/d_a_player_base.cpp) and the supplied USA revision 2 program. Fixed addresses in native adapters target USA Gold.

Only ship files listed by `public_files.py`. Generated headers, private manifests, native archives, local playtest states, previews and captured frames contain data from the user's games. Keep them in the private build workspace.


## Grabbable ice in snow stages

Call `from sprites import cube_install` and `cube_install.apply(target)` on the same disposable source folder used for the rider. Equivalently, run `python3 -B sprites/cube_install.py SOURCE_BUILD`. This independent step needs the current Unit packs from `tiles/tilepacks.py`. The course converter places Wii sprite 385 as a solid, slippery layer 1 tile at raw unit 0x377. Without this step, the cubes remain scenery with collision.

The adapter scans adjacent cells for player contact. Hold run toward a cube to lift it, then release to throw. A ground pound, a head bump, or a fire projectile can also clear a cube. Stacks settle into the vacated cell. Lifted cubes reuse the Power-Ups carry and throw simulation, so they use its six simultaneous moving slots. Untouched cubes cost no actor slots. The seven converted areas in 3-4, 3-5, 5-Ghost House, 6-1 and 9-5 all use the single-tile variant. Larger dimensions in edited Wii courses use a native box substitute. Moving cubes hit enemies but are not rideable platforms.

For a manual check in 3-4, stand on the first three-by-five ice wall and ground pound its right column. Turn left while holding run in the opening. Jump to the right with a cube overhead and release run over the red Koopa. The new projectile should knock it out and award 200 points. A fresh game boot is required between code revisions.

## Sand geysers, wind, water balls, flying lifts and campaign sound

These modules are independent. Use a fresh build folder when toggling features to avoid including stale generated files. Run the optional audio builder in place of the rider audio builder. With Yoshi disabled, pass `mount=False` and skip the two rider steps. The other features work without the mount. This example assumes the terrain hooks described above are already present.

```python
from sprites import ambient_audio, rider_assets, rider_install
from sprites import geyser_assets, geyser_install, storm_assets, storm_install
from sprites import bubble_assets, bubble_install, flying_assets, flying_install

rider_assets.generate()
geyser_assets.generate()
storm_assets.generate()
bubble_assets.generate()
flying_assets.generate()
ambient_audio.build(mount=True)

rider_install.apply(target, DEST / "romfs")
geyser_install.apply(target, DEST / "romfs")
storm_install.apply(target)
bubble_install.apply(target)
flying_install.apply(target, DEST / "romfs")
ambient_audio.install(target, DEST / "romfs")
```

- `bubble_assets` reads `Object/obj_waterfloat.arc` and `Stage/07-02.arc`. It links 78 coins to 27 water volumes by zone and source ID. `bubble_install` enables local swimming through Gold's `ActorBgCollisionCheck::checkWater` at `0x2182A4` and requests Gold's ordinary splash model in this room. The water movement follows the original easing and sixteen-pixel travel units. An eight-frame projection of the front shell approximates the Wii material scroll. Penguin swimming and sliding use the curved water surface. The module leaves unmarked trampoline actors untouched. Omit both bubble calls to use the platform fallback.
- `geyser_install` places the converted pillar in the mod's model directory. In 2-1, 2-5 and 4-Ghost House, marked vertical lifts use the original sand pillar's warning, rise, bob, fade and rest phases. A Gold one-way collider carries riders, and entering an active jet from the side gives the player a boost. The two surfaces scroll in opposite directions. Gold's opaque item shader requires a tapered rim in place of the source transparency. With the extension disabled, the lifts keep their stock motion.
- `storm_install` reads the 2-4 time and strength settings from the generated controller data. The gust, calm and warning phases span 242, 302 and 182 game updates. The player accelerates in a gust and retains collision with the ground and walls. The extension affects the player and particles only. The six-frame texture uses the Wii environmental cloud masks with the prototype frame labels removed.
- `ambient_audio` adds 21 numeric cues in the same archive as the base power-ups. It preserves the 26 rider events when the mount is enabled. Include `WiiAmbientSounds.hpp` to use the `wii_ambient` constants. The include defines `WII_AMBIENT_SOUNDS`. Call the installer after every other sound archive copy. The wind and geyser adapters detect this header automatically. When it is absent these two features remain playable without their optional sound effects.
- Chest and rescue calls can use `ChestAppear`, `ChestShake`, `ChestOpen`, `ToadGift`, `BalloonBreak`, `ToadFound`, `ToadHelp`, `MarioRescue` and `LuigiRescue`. Map and cannon calls can use `MapFoot`, `MapFootL`, `MapPipe`, `MapUnlock`, `CannonAppear`, `CannonTurn`, `CannonAim`, `CannonShot` and `CannonShine`. Environmental effects use `SandSign`, `SandSpout` and `Wind`.

To check the result, approach the first gap in 2-1. Enter the first column just as it rises. Mario should travel up to the three coins and be able to jump to the shelf on the right. Enter 2-4 and release the controls at the start. The wind should push Mario along the slope to the first question block. Wait for the clouds to fade, then reappear as the next gust builds.



For a water-ball check, start 7-2 with small Mario. Jump from the two bricks above the first Chomp into the round ball. Tap jump while holding Up to swim, then jump through the top toward the high ledge. After the cannon, swim through the moving coin formations and cross the wide horizontal pair. Each coin should move with its ball until collected. Missing the bottom of a sphere should end swimming immediately.

### Winged enemies in 5-5 and 7-6

Use your own Wii USA revision 2 Object files `met_pata.arc`, `met_pataBig.arc` and `manjirou.arc` with the two matching Stage archives. Generation produces three item models and `WiiFlyingData.hpp`. Rebuild the courses as well. The converter writes `0x57460000 | route_index` in the second settings word of each marked Gold horizontal lift. Disabling this module leaves the ordinary moving lifts available.

The two hooks replace the state update at `0x29BDE4` and the draw call at `0x29BA94` only on marked lifts in these courses. Gold retains its one-way collision and transports the rider. Source settings set each Para-Beetle's speed, direction and starting position. The small shell dips before lifting Mario, and the heavy shell sinks. Jump across eight different shells without standing on other terrain to release a 1-Up. The screen follows vertical movement, and the small shell stops high enough to leave headroom at the top of the 3DS view.

The ray adapter uses the original launch delays, three ascent speeds, gravity and return waves, with launch timing fitted to Gold's narrower camera. Each species shares its original flying cycle across visible actors. The single-material ray omits a separate scrolling lens layer. Wing motion uses the original joint weights. The native reward item and contact sounds use Gold's effects.

To verify, start 7-6 and jump onto the first red shell. Wait for it to rise and then jump onto the heavy shell. Mario should sink while standing still. Start 5-5 and jump onto the ray leaving the first bank. Follow the next waves to the first Star Coin.

## Frozen Munchers and coins in 9-7

Enable `TWIN_THAW` when staging both the course and the native tileset. Supply Wii USA revision 2 `Object/pakkun_black.arc`, `Object/block_ice.arc`, `Object/coin.arc`, `Stage/09-07.arc` and `Stage/Texture/Pa2_kori.arc` through the usual input paths. For a single-file adapter, run this after both `romfs/Course` and `romfs/Unit` have been built.

```python
from sprites import thaw_install
thaw_install.apply(target, DEST / "romfs")
```

In a modular build, call `thaw_assets.install(DEST / "romfs")` after staging and copy `WiiThaw.hpp` and `WiiThawGame.hpp` into the temporary source folder. Include the game header after the campaign definitions, call `wii_thaw::tick(p)` once in the player update near `auto now=contact(p)`, and call `wii_thaw::clear()` on session reset. Guard all three with the same switch. This feature uses no extra binary hook addresses. When disabling it, restage the unmodified output of the normal course and tileset conversion.

All 147 frozen Munchers and 132 frozen coins support the player on slippery ice. Fire Mario, Fire Bros and Fire Piranhas can melt one cell per hit. Exposed Munchers use Gold's upward spike damage and the ten-frame attack from the supplied skeleton. [Munchers ignore ice shots in Wii](https://www.mariowiki.com/Muncher#New_Super_Mario_Bros._Wii). Released coins use the native collectible terrain tile. The bake uses side views of the model with the original ice and coin textures. Two adjacent half-grid coins are rounded left together to fit Gold's collision grid. Slot 2 cells 256 through 267 are reserved in converted `Pa2_kori`. Keep these indices in sync with `WiiThaw.hpp`.

To check the result, throw fireballs across the first bank just before the green pipe. The ice breaks away to expose animated jaws. Try an ice shot there and check that it leaves the hazard exposed. At the first suspended row of coins, melt one and walk into it. The coin counter should rise by one and the support under that coin should disappear. A shot from below can open the same row.


## Moving pipes

Enable `TWIN_PIPES` to replace the short static pipe fallbacks in 4-Airship,
7-1, 7-4 and 9-4 with 80 moving native solids. Both Gold course staging
and the Wii input path `NSMBW_OBJECT/obj_dokan.arc` are required. Run
the generator first, then patch the private staging directory.

```python
from sprites import pipe_assets, pipe_install
pipe_assets.generate()
pipe_install.apply(target, DEST / "romfs")
```

A modular builder can call `pipe_assets.install(DEST / "romfs")` after
course staging, copy `pipe_install.HEADERS` and the generated
`WiiPipeData.hpp`, then include `WiiPipeGame.hpp`. The lifecycle calls
are `wii_pipe::fetch(resources)` before course model loading,
`wii_pipe::clear()` during actor reset and
`wii_pipe::unload(ResourceMgr::instance)` after reset. This module has no
per-player tick. Guard all calls and both hooks with the same switch.
Disabling the module requires restaging the original four courses.

The hook list is `pipe_install.HOOKS`. Gold USA `mw_bl(0x003dda50)` replaces
ObjPol's state dispatch at `0x001387b0` only on tagged pipe solids.
`mw_bl(0x003dd584)` draws their Wii mesh in place of the ordinary platform
renderer at `0x0023f278`. All other actors still call the stock functions.
The installer adds sprite 192 with an unused-nibble signature and a bounded
index into the generated placements. Motion reverses with no dwell and uses
the two lengths and half-pixel step on the original Wii sprite. Gold
activation and culling determine when its local clock starts.

Verify the first green entrance of 7-4 from below. Ride the first moving
yellow pipe through a complete cycle. In 9-4, the blue floor and ceiling
pair at x=1632 should maintain an 80-pixel opening while the player rides.
These moving pipes are solid platforms. The adjacent enterable pipes retain
Gold's regular tile and transition handling.
