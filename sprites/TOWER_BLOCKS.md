# Brown tower blocks

Enable `TWIN_TOWER_BLOCKS` to render the 23 Wii type 356 blocks in the first and sixth towers. The Gold type 189 platform supplies the motion, event handling and collision. Only its draw call changes. Each placement uses its original width and height with a two-cell minimum.

## Build

Supply the original course archives in `NSMBW_STAGE`, `lift_zen_toride.arc` in `NSMBW_OBJECT`, `Env_course.arc` in `NSMBW_ENV` and the USA Gold RomFS in `NSMB2_ROMFS`. Set `NSMB2_POWERUPS` to the power-up source checkout.

1. Run `sprites.tower_assets.generate(output)` with the same import paths as the other sprite compilers. It returns the eleven model keys.
2. Copy `WiiTowerData.hpp` to the generated headers and each returned key with the `.bcres` extension to `Model/Item`.
3. Include `WiiTowerBlocks.hpp` after `WiiItem.hpp`. Use the regular resource callbacks `wii_tower::fetch(resources)`, `wii_tower::clear()` and `wii_tower::unload(ResourceMgr::instance)`.
4. Include `ObjPolDraw.hpp` once after the enabled pipe and tower modules when either one is enabled. This file owns Gold USA address `0x003dd584`. Moving pipes retain their separate movement callback at `0x003dda50`.
5. Run `python3 sprites/tower_test.py` with the same inputs. Tests cover placement counts, inset centers, bounds, winding, model payloads and the shared renderer.

A single immutable mesh resource is loaded for each distinct size in the current course. The first tower uses 435,584 bytes of model files and the sixth uses 43,264 bytes. Model instances are per placement so two blocks of the same size can move independently. The module releases those instances before unloading their resources.

## Source checks

The Wii shape code uses nine stretched sections with a tenth mesh for recessed dots. Its centers are spaced 48 by 32 world units. The compiler carries over each root-bone translation, RGB565 samples and signed material tints. Gold approximates the two scene light maps using vertex lighting and ETC1. Small differences in color and highlight interpolation remain.

In the supplied Wii build, the movement setup at `0x800d7350` and the corresponding USA Gold routine at `0x00244c34` use a signed distance of 16 units per tile, speed steps of 0.25, 0.5, 1 and 2 units per tick, acceleration equal to speed squared divided by 16, and end delays of 16 times the stored value plus one interval. This module leaves those parameters unchanged.

Gold's draw callback compares the current Wii campaign key, room, original top-left spawn and dimensions with the compiled placement table. Unmatched actors and actors outside those courses follow their usual renderer. The check uses USA Gold's ObjPol spawn copy at actor offset `0x1984` established by `0x003dd5d0`.

For a focused emulator check, begin the first tower as Small Mario without the item picker. Run to the first rising block, wait for it to return, jump onto it and ride to the top. Compare the recessed centers and bevels while the block is moving. Repeat with moving pipes disabled and check that the normal Gold campaign retains its own tower art.
