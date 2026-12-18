# World 5 moving brambles

This optional module reads the private World 5 model, its five 90-tick CHR0 transitions and the state labels on the Wii route table. It samples each rotating thorn mesh in 12 orientations, deduplicates identical renders and packs a 256 × 512 ETC1A4 sheet. The 22 picture panes use independent position and crop data. The sampled motion follows the source curves. The clipping mask is a screen-space approximation of each winding vine.

## Build and test

Use the same absolute `NSMBW_WORLD_MAP`, `NSMB2_POWERUPS` and `NSMB_DUAL_OUT` settings as the main build. Generate `W5.json` with the scenery projection step first. The builder uses the renderer in `scenery/routes` even when the separate route reveal feature is disabled.

```text
python3 scenery/vines/vine_art.py
python3 scenery/vines/test_vines.py
```

The build writes only local generated files under `NSMB_DUAL_OUT/scenery/vines`. Keep the PNG, JSON and both generated include files private. To exercise the controller and journal, add `--arm-source` and the build's integrated ARM source directory to the second command. This compiles the real travel and save headers for a host simulation of all three layouts, legal clear masks, locked targets, directional selection, touch journeys, interrupted transitions, normal saves and version-one journal import.

## Gameplay

A state letter on a Wii road identifies a layout in which brambles occupy that segment. Route planning uses only clear gates and the current layout's open roads. A route to an unlocked destination first tries an open detour. If none exists, the controller finds a sequence of legal walks and authored layout transitions. The supplied transitions omit B to A, so that change goes through C. Entering a locked course remains impossible even when another state would expose its path.

The exact Wii trigger policy has not been verified. The adapter cycles A to B to C on successful World 5 main-course returns, and also shifts when needed for an unlocked destination. A fresh press or tap finishes an active transition. Only the destination layout persists in `Record.events[63]`. An interrupted transition resumes in that layout without restoring a partially completed walk. No journal expansion is needed.

## Integration

Enable the code and layout together with `TWIN_VINE_EVENTS`. Otherwise retain the original static map and controller. Copy `VineRoutes.hpp`, `VineEvents.hpp`, `VinePaths.inc` and `VineData.inc` into the ARM source. Use `vine.cjs` with the map painter and add 22 numbered `WiyVine` panes on World 5 immediately above its base scenery. They share `TwinEventVine`.

Travel stores the chosen vine state at the start of a trip. Filter planned links with `vines::walkable`, sample their actual points with `vines::route` and prefer open direct links in directional selection. Permanent unlock checks remain unchanged. Reset temporary state at map arrival, apply `vine_events::completed` before committing a successful clear and try `vine_events::detour` when an unlocked trip cannot be planned. Run `vine_events::handle` after the startup guard and draw the animated panes behind map markers.
