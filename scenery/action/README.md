# Map actions

Select `map-action` to build the extra encounter poses and moving landmarks. Its
only feature dependency is `map-motion`, which already selects map events and
unlock animations. The inputs are the same local Wii objects, world maps,
and native 3DS layout sources used by those features. All generated images
and pose tables stay in the configured private build cache.

For an incremental build, set the normal input variables and `NSMB_DUAL_OUT`
to your generated cache. Run these programs from the project root in order.
The first three are only necessary if the matching cache files are absent.

1. `python3 scenery/projection.py` creates the region and landmark tables.
2. `python3 scenery/events.py` renders the event sheets and patrol metadata.
3. `python3 scenery/mapchips/props.py` renders the common prop sheet.
4. `python3 scenery/action/action.py` writes `scenery/events/Action1.png` through
   `Action8.png`, `ActionProps.png` and `Action.inc` under the cache.
5. `python3 scenery/action/test_action.py` checks the guards and atlas bounds,
   then builds and runs the host replay with single and double resolution maps.
6. Rebuild the selected feature plan using that cache. Refresh the executable
   and both characters' map layouts together. The compiled UV table depends
   on this exact sheet. Removing the feature restores the original sheets.

## Renderer and playback

The host renderer uses the original Wii models, skeleton tracks and two texture
curves. It supersamples local poses and applies material lighting, soft contact
shadows and edge coverage. Eight walking poses, four contact poses and two
defeat poses share each existing encounter sheet. The first Goomba frames
retain the rescue intro's original coordinates. The ambient bottom row is
identical to the original sheet. No gameplay ranges or persistent data change.

The home pennants and final gate use unused patrol panes. Ten successive
cloth samples, a pole, a combined replay flag and four moving poses for each
door fit in the existing walking sheet. The landmark response uses a crop
of the original projected building. With `landscapes` enabled, the crop borrows
the visible high-resolution texture via each pane's own material. It splits
the two towers crossing a page boundary into matching pieces. If the detailed
map could not load, the building stays still and the door and flag still run.
The base feature adds no map panes, runtime allocations or new file accesses.

Motion follows the authored shake and flag growth curves. The door swings
are retimed to the existing transition duration. Alert, attack and retirement
poses are triggered by the current encounter and return states. These are
projected views, with no new 3D geometry or independent physics on the 3DS.
