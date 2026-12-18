# Animated route changes

The optional map renderer samples 14 CHR0 clips from the same local Wii world archives used by the static maps. The map still uses the existing Gold save flags. Unopened paths start in their source poses. A newly cleared exit animates independently while any previously cleared exits remain open. Skipping the reveal finishes it immediately.

## Build

Set the same absolute `NSMBW_WORLD_MAP`, `NSMB2_POWERUPS` and `NSMB_DUAL_OUT` paths as the main scenery build. Set `TWIN_MAP_PROPS` consistently when rendering the maps, baking the route atlases and encoding the layouts. Run these Python entry points from the project root.

```text
python3 scenery/routes/route_art.py
python3 scenery/routes/test_routes.py
```

The first command generates six closed maps, six small straight-alpha sheets, a JSON manifest and a matching `RouteData.inc` under `NSMB_DUAL_OUT/scenery/routes`. The second checks all animation bounds and compiles a host test for the in-game drawing code. Python 3.9 or newer and a C++17 compiler suffice. The generated art, pose data and test binaries are local build outputs. Keep them out of the source distribution.

For tighter archive limits, setting `TWIN_ROUTE_COMPACT=1` before running the first command reduces the World 2 and World 6 sheets from 256 × 256 to 256 × 128 pixels. This saves 32 KiB in either active layout. Moving poses lose detail. Settled poses remain full size on both maps.

## Integration

Enable these steps together. The optional package uses `TWIN_ROUTE_EVENTS=1` in the build environment.

1. After the other map textures in `select/walk.cjs`, call `require('../scenery/routes/route.cjs')(require('./paint.cjs'))`. Route sheets are named `TwinEventRouteN` to select ETC1A4. Encode the opaque `TwinPatch` images with ETC1. Write the **padded** width and height into each BCLIM footer, matching the texture data and the denominators used for UVs. Reporting a logical height of 320 for a 512-row texture stretches the scenery vertically in Gold.
2. In `select/map_ui.py`, just after adding `WiyScene`, use `add(a,'WiyRoute','TwinEventRoute%d'%i,9 if i==8 else 4)` for worlds 1, 2, 3, 6, 7 and 8. Place patch, character and HUD panes above these.
3. Copy `RouteEvents.hpp` and the matching generated `RouteData.inc` together into the ARM source directory. Include the header inside the campaign namespace after the definition of `record()`.
4. In `arrive()`, call `route_events::reset()` before handling a return. Call `route_events::begin(previous,flags)` when a new normal or alternate exit starts its 110-tick reveal. In `mapInput()`, reset on a dismissing button press or tap after the startup guard. Use `if(ripple && route_events::advance())` around the entire reveal update so a held camera frame cannot replay a cue.
5. In `drawRegion()`, call `route_events::draw(p)` just before `drawEvents(p)`. World 8 needs the final raised 8-7 anchor from the updated `scenery/projection.py`.

## Motion and constraints

The first 64 input ticks cover Gold's return transition. Playback follows the original motion keys after that. Each pose is an integer crop in map space. World 1 has a two-frame sampling interval for the double sprout. The other changing meshes use several timed snapshots. Clouds slide along their source curves, the lava stones rise behind a fixed waterline, and each pier extends with its nested joints. Shadows and occlusion between independent pieces are approximations. The World 7 clouds use a reduced texture size. Only the current map sheet is resident. The route data adds no permanent save bytes.
