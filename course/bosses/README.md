# Four optional battles

The module adapts the three airship fights and the last tower for Gold. It uses the player's local Wii models and animation clips. The attack patterns, timing, collisions and camera-sized arenas are implemented for the 3DS engine. Original Wii encounter scripts do not run here.

| Course | Arena | How to win |
| --- | --- | --- |
| 4-Airship | Bowser Jr. hovers and fires from his small car | Jump from the side platforms and land on his head |
| 6-Airship | Mario rides a second car | Steer with the D-pad. Press jump, run or action to dash. Ram Junior into the electrical wall while avoiding it yourself |
| 8-Airship | Bowser Jr. drops a spiked bomb | Ground-pound the deck when the bomb is resting and Junior is over it. This launches the bomb upward |
| 8-Tower | Kamek rides moving slabs, teleports and transforms blocks | Jump between the two rows and stomp him. Magic can turn a slab into a Goomba, Koopa, Buzzy Beetle or Mushroom |

Each encounter requires three hits. The defeat animation leads to Gold's normal exit. The campaign handles the return to the map and save.

## Build from local extracts

Use the root builder to enable the module for a playable installation. For a standalone pack build, run these commands from the project root after configuring the environment.

* `NSMBW_OBJECT` contains `kameck.arc`, `boss_kameck_block.arc`, `koopaJr.arc`, `koopaJr_clown.arc`, `koopa_clown.arc` and `koopa_clown_bomb.arc`.
* `NSMB2_ROMFS` points to the extracted USA Gold game data.
* `NSMB2_POWERUPS` points to the power-up module with the model tools under `tools`.
* `NSMB_DUAL_OUT` is a private build directory outside the source tree.
* The sibling modules `sprites`, `tiles` and `course` must be available. Course conversion also needs `NSMBW_STAGE`.

```sh
python3 -B course/bosses/build.py --out "$NSMB_DUAL_OUT"
TWIN_EXCLUSIVES=1 python3 -B course/build.py 04-38 06-38 08-38 08-22
```

The first command writes six `romfs/Model/Item/TwinBoss*.bcres` files, an animation header named `BossAssets.hpp`, and `boss-assets.json` with SHA-256 digests, byte lengths and vertex counts. Keep all these generated files private. The second command builds just the four courses for inspection. Use a separate directory for a partial build so the course report for a full build stays intact.

## Runtime contract

`Core.hpp` is a frame-stepped simulation. Local positions are in Gold pixels with the deck at height zero. `Bosses.hpp` translates between these positions and the engine, maintains the models and effects, and reports contacts to Gold. It expects the engine headers including `BsArea.h`, the campaign hooks, the same actor and item helpers used by the power-up module, and the generated `BossAssets.hpp`.

The runtime checks the stage key, zero-based area 1 and a single location covering the battle area. The location is at (64, 320), size 320 × 192. IDs 241–244 represent Kamek, the fire fight, the car duel and the bomb fight in that order. Only the matching models load in each room. Rendering uses the regular owner and session checks.

| Callback | Placement |
| --- | --- |
| `exclusive::load(resources)` | Stage resource load |
| `exclusive::tick(player, marker, z)` | Player update after collision bounds are available |
| `exclusive::draw(z)` | Owner's draw pass |
| `exclusive::commit()` | Before graphics submission |
| `exclusive::clear()` | Stage teardown and player reset |
| `exclusive::unload(resources)` | Stage resource release |

Build the courses and the runtime with the same `TWIN_EXCLUSIVES` setting. Disable it for both to use stock Gold Reznor battles and skip the six models. A normal donor room has no matching marker and cannot accidentally engage these callbacks.

## Tests

The host tests use a C++17 compiler with assertions enabled. They need no game files or emulator.

```sh
c++ -std=c++17 -Wall -Wextra -Werror course/bosses/test.cpp -o "$NSMB_DUAL_OUT/test-battles"
"$NSMB_DUAL_OUT/test-battles"
```

They check the hit windows, cooldowns, summoning, slab return, dashes, electric walls, timed explosions, three-hit defeat, shutdown and a 36,000-frame idle simulation per battle. In-game checks should additionally confirm the approach door or pipe, character and projectile rendering, player damage, defeat, map unlock and save. A normal victory must report Gold's clear state 2 and an alternate-route flag of zero.
