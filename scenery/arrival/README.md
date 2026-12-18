# First arrival on World 1

The opening map event uses the route projection from World 1, the ship and its rotor animation from WorldMap/cobKoopaShip.arc, and the boss with his jump, landing and idle animation from Object/larry.arc. These assets are read from the two configured source directories. Only the generated map layout needs the two small sheets. The optional movie reel is separate.

TWIN_MAP_ARRIVAL requires the campaign camera, map HUD, map action and hero motion with avatars. It works with or without the hint theater and opening movie. Include Arrival.hpp and ArrivalDraw.hpp in the generated ARM sources. Enabling the feature for the World 1 render also generates Arrival.png and Larry.png under the scenery output folder. To refresh just these sheets, run `python3 scenery/arrival/arrival_art.py` before rebuilding the layouts. Run `python3 scenery/arrival/test_arrival.py` on the new sheets to check atlas borders, pose counts, save guards, camera endpoints and skip behavior.

The sequence is queued when opening a blank Wii slot. The game already writes the initial position on return from the opening movie. The pending sequence survives that write in memory only, so no change to the journal or migration is required. An active slot resumes its map immediately. A player with an uncleared fortress can still see Larry on the turret. On the first fortress clear, Larry jumps toward the castle via 1-4 and 1-6. The camera returns to the tower for the route reveal. A, B, Start or a tap skips the chase after the previous input is released. Replays and completed saves leave the event finished.

After a neutral sample on the map, press A, B, Start or tap to skip. A held button from file select or the movie cannot skip the map. The input used for a skip is consumed. The short return movement finishes at the normal World 1-1 entrance.

The camera path and the leap follow the measured Wii event, adapted to 400 by 240. Mario pauses on the start arrow then continues to 1-1 so the first A press can enter the course. The Wii original stops on the arrow. The party walk does not edit route progress. The landing and footsteps use their own existing cues when available.
