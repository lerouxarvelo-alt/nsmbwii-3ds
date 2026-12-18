# World 3 switch

This optional map module samples the local `CS_W3.arc` and `cobHatenaSwitch.arc` files. It reads the moving course stop, the button's three distinct compression poses and the wireframe and red block materials. Both transition directions use their own CHR0 tracks and CLR0 alpha keys. The model is drawn at 1.5 times its projected size for the handheld display. The platform uses eleven sampled poses per direction. The stop position still follows each source tick.

With the normal scenery build environment set, run these Python entry points from the project root.

```text
python3 scenery/press/press_art.py
python3 scenery/press/test_press.py
```

The output directory is `NSMB_DUAL_OUT/scenery/press`. Keep the generated atlas, animation table and binaries local. Build the native map with `SwitchPress.hpp` and the matching `SwitchData.inc`. Call `press.cjs` with the map painter after the static `TwinPatch3` would otherwise be written. The existing patch pane and the extra `WiySwitch` pane share the 128 × 256 opaque texture. Hide the ordinary course dot for the switch itself.

Include the header after `redOn()`. Call `switch_press::reset()` on arrival and `switch_press::begin()` when the existing red switch flag changes. On World 3 use `switch_press::draw(p,patch)` for the patch, add `switch_press::stopOffset()` to the screen Y of 3-4 and subtract `switch_press::lift(trip.x,trip.y)` from the walking character's screen Y. This leaves the stage variant, permanent switch flag and other worlds unchanged. The host test covers both directions with and without the route reveal. With the reveal enabled, the switch compresses on the descent of the existing hop.
