# Map transfers and junctions

This module uses the existing route coordinates and stage permissions. A secret exit in World 2 or World 6 leads into a pipe. The map avatar dips below its edge, the camera pans between the two openings, and the avatar reappears. World 3 uses its two snowy scroll boundaries instead. The curves run for 80 map ticks. That duration and the camera easing are adaptations. The three sets of entrances and both climbing directions come from the supplied route data.

World 9 retains the final-castle requirement and the individual Star Coin checks. The generated graph has one access edge from Start to each stage. The visual paths share junctions. `transit::join` joins the selected legal legs at the first matching junction so a trip between adjacent courses avoids a detour to Start. The directional selector prioritizes the nearest visible stop on this map.

With route animations enabled, the optional overpass uses `WiyPier` after the avatar on World 8. It redraws a strip of the current bridge material over a player on the lower stepping stones. The two horizontal routes stay above the bridge. It reuses `TwinEventRoute8` and adds no texture or persistent save field.

Build with `TWIN_TRANSIT` and `TWIN_HERO_MOTION`. Include `Transit.hpp` before `Trip` and use `transit::duration` for mode 2. Call `transit::join(*this)` after advancing to an interior point, and apply the adjacency score penalty only if `transit::preferLink(w)`. In the camera handler, call `transit::camera(trip,x,y)` before calculating scroll bounds. Suppress encounters and walking sounds while `transit::transfer(trip).active()`. Its `sound()` field triggers the native map pipe effect at each opening. Include `Overpass.hpp` only with `TWIN_ROUTE_EVENTS`, and call `transit::overpass(p)` after drawing the party.

Run the host test against the generated ARM source directory. It exercises transfer cameras, clipping, original access rules, all World 9 coin masks, both directions of each connection and both values of `TWIN_UNLOCKS`.

```text
python3 scenery/transit/test_transit.py --arm-source path/to/arm/source
```
