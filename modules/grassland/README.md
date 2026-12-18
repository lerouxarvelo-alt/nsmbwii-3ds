# World 1 island and route board

Choose **Wii Save** to see the island. The **3DS Save** entry keeps Gold's own map. In Wii Save, hold **Select** and use the D-pad to look around. Release **Select** to ease back to the player. Tapping a stop on the lower screen requests a trip using the same unlock rules as walking. The highlighted stop and its route stay put during a survey.

## Geometry and materials

[The island pass](../../scenery/grassland/__init__.py) feeds the source World 1 meshes, materials, altitude joints and placement data into the [scene builder](../../scenery/render.py). [Lighting](../../scenery/grassland/light.inc) treats roofs, rock, wood, grass, water and the sky separately. The 3DS reads a preprojected island, two high resolution detail sheets, the far ridge and a cloud sheet. Moving parts are drawn separately. This limits memory use and lets the camera follow a path or pan across the scene. The source projection is fixed, so the perspective during lateral camera travel can differ from a full 3D render.

The route projection is 1,024 by 256. [Lens](../camera/Lens.hpp) keeps terrain, stops and actors registered while panning and during the arrival, tower and castle events. [Travel](../map/Travel.hpp) owns the route graph. [Route events](../../scenery/routes/RouteEvents.hpp) own the road reveals. Preserve the shared anchors when changing a model or its height.

## Separate animated parts

- [Weather](../../scenery/grassland/weather.py) reads 15 cloud placements and their depths. [Parallax](Parallax.hpp) uses nine panes and moves the distant ridge. The [plant sampler](../../scenery/grassland/motion_art.py) builds 276 poses for 74 groups. Its 84 texture rows are reserved on each detail page.
- [Door sampling](../../scenery/grassland/gates.py) and [Entrance](Entrance.hpp) control the gate and house poses. [Arrival](../../scenery/arrival/Arrival.hpp) coordinates the opening, tower departure and camera return.
- [Airship art](../../scenery/grassland/airship.py) and [Flight](Flight.hpp) separate the propellers, turn, ascent and departure. [Cruise](Cruise.hpp) moves the ship behind the roof or in front of it. The map loads the 512 by 512 compressed page `B1.bin` from the overlay. A cleared save hides the ship on reload.
- [Goomba art](../../scenery/grassland/lookout.py) and [Lookout](Lookout.hpp) animate the crossing. Its four stopping points also drive the encounter. [Map events](../events/MapEvents.hpp) decide when contact opens an arena. The save journal owns the encounter, payout and cooldown.
- [RouteBoard](RouteBoard.hpp) shares touch and drawing coordinates. Change [the miniature](postcard.cjs) and [board art](board.cjs) together when adjusting the lower screen.

## Regenerate and test

Use the [World 1 preset](../../presets/world-one.json). Set `NSMBW_WORLD_MAP` to the extracted WorldMap directory and `NSMBW_TITLE_DIR` to the extracted US/Layout directory, including `corseSelectUIGuide/corseSelectUIGuide.arc`. The [build instructions](../../README.md) cover the other inputs. Rebuild from local sources after editing geometry, camera, lighting or sheets. A prepared cache carries the old pictures.

Run [the host checks](../../tests/check.py) on the new work directory. [The sheet checks](../../tests/grassland_checks.py) verify path clips, cloud coverage, texture packing and the two map-only pages. [WorldOneIsland](../../tests/WorldOneIsland.cpp) checks panning, camera interruption, turn poses, patrol movement and the airship orbit. [GrasslandArrival](../../tests/GrasslandArrival.cpp) exercises each eligible skip time. [The board test](../../tests/W1Board.cpp) checks controls, locks and route choice. For the actual game sessions see [the World 1 test notes](../../qa/WORLD_ONE.md).
