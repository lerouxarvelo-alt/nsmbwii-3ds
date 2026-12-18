# Wii 4-5 Cloud Blocks

The adapter consumes all ten Wii type 370 records. Six main-path blocks and four bonus blocks are separate solid actors. A head bump or a ground pound opens a block once. Each block releases a coin-throwing Lakitu. Defeating Lakitu leaves the steerable cloud. Use the direction pad to move and Jump to dismount.

## Integration

Apply `cloud_sprites.patch` to the course adapter. This removes the former stand-ins. Rebuild course 04-05. Define `TWIN_CLOUD_BLOCKS=1` in the assembled ARM target and use the usual private input directories. The asset generator reads `NSMBW_STAGE/04-05.arc`, `NSMBW_OBJECT/block_cloud.arc` and a Gold model container through the shared rider tools. It exports the two rigid meshes, 60 animation frames and placement records into the private rider cache.

```python
from sprites import cloud_assets, cloud_install
from sprites.rider_config import OUTPUT

cloud_assets.generate(OUTPUT)
cloud_install.apply(assembled_source, romfs, OUTPUT)
```

`cloud_install.POINTS` lists the seven callback locations for projects which compose headers directly. Link the shared `WiiItem.hpp`. Use `CloudBlock` from the optional ambient sound bank for Wii cue 634. The native actor uses Gold's original Jugem body, cloud and movement clips. The block body and eyes use Wii geometry, texture pixels and wait animation. The offline test checks both model names and all seven motion names against `NSMBW_OBJECT/jugem.arc`. Matching names alone cannot establish pixel-identical art.

On Gold USA the two BL hooks at 0x0043DAFC and 0x0043F478 select and register a native coin projectile. Both check that the thrower belongs to a coin cloud released by one of these blocks. Other Lakitus retain their ordinary behavior. The cloud timers use 600 frames per configured unit. The contact guard releases directional control to the native Cloud state after a Propeller drill.

## Checks

Run from the project root after generating the assets.

```sh
python3 -B -m sprites.cloud_test
c++ -std=c++17 -I"$NSMB_DUAL_OUT/rider_build" sprites/cloud_test.cpp -o "$NSMB_DUAL_OUT/cloud_test"
"$NSMB_DUAL_OUT/cloud_test"
```

The end-to-end emulator replay began with Small Mario and the picker enabled. It used Propeller and Star, entered the real bonus pipe, opened a block, dislodged Lakitu, flew to the third Star Coin, dismounted at the return pipe and cleared the flag. The clean replay returned to the map with all three coins. Separate short fixtures verified ground-pound triggering and collectible coin throws. Physical hardware remains untested.
