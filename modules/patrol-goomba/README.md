# World 1 Goomba patrols

`patrol-goomba` builds on [rescue](../rescue). The map's roaming enemy, contact, retry, reward and cooldown remain in the campaign code. The first arena keeps its eight normal enemies. The additional behavior only runs in the first area of encounters 34 and 35.

* [PatrolGoomba.hpp](../../sprites/PatrolGoomba.hpp) defines body shapes, split rules, child spawn speeds and ice shell sizes. A normal stomp on a medium Goomba releases two small ones. A huge one splits into two medium ones or, after a ground pound, four small ones.
* [PatrolGoombaGame.hpp](../../sprites/PatrolGoombaGame.hpp) handles gameplay. [PatrolGoombaArt.hpp](../../sprites/PatrolGoombaArt.hpp) draws the body, face and split poses. The [asset builder](../../sprites/patrol_assets.py) reads the supplied Wii object archive and prepares four independent animation files for the 3DS.
* [PatrolGoomba.cpp](../../tests/PatrolGoomba.cpp) covers the rules. The [emulator inputs](../../qa/world-one/) start the three fights from a cleared 1-4 file. Three ordinary stage clears must separate each pair. A separate retry starts before the third encounter.

## Spawn checks

When a parent splits, each child needs the ordinary Gold Kuribo actor descriptor at creation time. The manager reads the visible bounds and the spawn flags before the first tick. Giving it only a profile ID can produce a working fight in Azahar with invalid reads on every child. See [the spawn packet](../../sprites/PatrolGoombaGame.hpp) and the memory check in [the session audit](../../qa/check_world_one.py).

The regression cases include one session with all three patrols, a ground pound and retry in the giant encounter, and a loss after the castle followed by a new launch. The last pair also verifies that the next visit pays only once and leaves the 24 course coins intact.

For a new patrol, use a distinct encounter key and check the area before activating a custom actor. A rule for this arena should never replace normal course enemies.
