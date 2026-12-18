# Underground crystal groups

`TWIN_CRYSTALS` enables the eight paired t96 and t361 groups in World 1-2, area 2, zone 0. It preserves the original layout and the native movement IDs of the 20 rotating coins, 15 bricks and question block. A separate optional component reacts to blue POW impacts.

## Builder

Apply `crystal_sprites.patch` to the course adapter once. Set `TWIN_CRYSTALS=1` for the room conversion and define it in the matching game build. Rebuild W01-02 and the code together, including when switching the feature off. The adapter marks the eight native CenterSwing actors with the source IDs in the range 0xc0 through 0xc7. It emits no checkerboard bodies in that room.

The build uses the project's `NSMBW_STAGE`, `NSMBW_OBJECT`, `NSMB2_ROMFS` and `NSMB_DUAL_OUT` settings. Run with the project's sprites and course helpers importable. The private object input is `lift_zen_chika_pori.arc`. The converter checks the source hash, all links and material controls, pose sizes, and the reflection animation keys before writing the local generated directory.

```python
import crystal_assets
import crystal_install

crystal_assets.generate(generated)
crystal_install.apply(source, romfs, generated)
if pow_blocks:
    crystal_install.pow_coins(source)
```

Call these on the generated local source tree after assembling the ordinary ice, reward, cargo and blue POW adapters. The installer copies the runtime headers and generated models into their proper locations. A framework using its own integration points can place the same calls as listed in `crystal_install.POINTS` and apply the extra guarded `Game` and reward calls in `patch`. The optional POW integration lives in `pow_coins`. Keep generated model resources, stage-specific records, controller captures and game files private.

## Runtime

- USA Gold `0x00222110` is the call from CenterSwing to its normal update. Keep the native phase, events and group broadcast. For marked pivots only, expose the Wii sample before the next advance, quantize to 16 bits and retain the dwell. The source phase advances by 96 or −96 units of a 65,536-unit turn with a 16-frame hold at either end and an 11.25° maximum displacement. The original Wii implementation is in `d_basesNP.rel` at file offsets `0x106d70` and `0x106e20`.
- Model data comes from the original three mesh sizes. Each instance uses a rigid transform around the authored pivot. The reverse-swing medium variant uses a separate vertex buffer. The native material adds the base texture and a moving reflection. The converter carries over the Wii base textures, wrapping coordinates, two reflection maps, TEV colors and 360-frame SRT0 cycle. Lighting uses per-vertex reflection sampling, so exact fragment colors can differ from Wii GX.
- The player, enemies and shells use a rotating native rectangular collider. The custom ice sampler uses the same surface for shot bounces, cubes and moving floor contact. Gold resolves the transforming question block first, preserving Small Mario’s mushroom. The tagged moving Ice Flower stays matched by its transformed center.
- With blue POW enabled, USA Gold `0x002e1d20` updates a detached ActorCoinAngle after the pivot and before its native coin checks. Pickup, score and life awards remain with the native coin. Star Coin handling stays separate. The fall starts at +0.8 units per frame with −0.1 acceleration and a −4 terminal speed. The three vertical rebound speeds are 2, 1 and 0. The first rebound uses a local random horizontal kick in the original range. The exact kick can differ from Wii. A dropped coin expires in 660 ticks and blinks during the final 180. The Wii state and timer are in `d_enemiesNP.rel` at `0x42c30` through `0x42da0` and the original DOL at `0x800272f0`, `0x80027b00` and `0x80027d70`.

## Tests

Build the local host test after generating the private tables.

```sh
c++ -std=c++17 -Wall -Wextra -pedantic -I"$generated" crystal_test.cpp -o "$out/crystal_test"
"$out/crystal_test"
```

In a fresh Super Mario file, enter 1-2 through the normal pipe. Strike the blue question block on the first crystal, collect the Ice Flower and collect the three coins at the right bank. Freeze the Goomba on the next large crystal, jump beneath the upper crystal for Star Coin 1, then carry the frozen Goomba across the gap onto the two pivoting brick groups. Pick up and throw the blue POW to release the nearby ceiling coins. Verify the coins bounce, settle, move with solids and add to the native total once each. Check a Small Mario file independently for the mushroom. The debug-only `TWIN_CRYSTAL_TRACE` records pivots, poses and detached-coin counts.
