# House visits

`house-events` extends [grassland](../grassland) with the side-house visit state and the departure effect. Select it together with `friends` and `map-audio`. The build needs the local Wii map effect resources under `NSMBW_EFFECT`.

* [HouseStops.hpp](HouseStops.hpp) checks the existing completion bits for regular nodes 27–29. Finishing a minigame consumes the visit even if no reward is won. The road stays open. Game Over and Continue restore these three stops without resetting stage clears or Star Coins. A reload reconstructs spent sites directly.
* The gift at Start has a separate field. Taking its prize never uses the regular house. For the supplied USA Rev 2 single-player rescue, final timer digits 0–2 give green, 3–8 red and 9 Star. The zero ending has one firework. These thresholds follow the local disc's result branch and destination actor selection.
* [HouseReturn.hpp](HouseReturn.hpp) uses the same camera as the road and displays a newly rendered empty plot under each disappearing regular house. The projected animation reverses the house arrival curve over 30 ticks. [HouseDust.hpp](HouseDust.hpp) and [house_dust.py](house_dust.py) implement the smoke and glow from the source effect in 11 reused panes. Playback is transient. Only the visit result is saved.

Validate a new build with the house, spent plot, Game Over and Start reward cases in [the World 1 tests](../../qa/WORLD_ONE.md). Check both the lower button and the physical A button, including after leaving and revisiting the node.
