# New Super Mario Bros. Wii on 3DS · World 1

[![World 1 mod trailer. Click for the 60-second MP4.](docs/media/trailer.jpg)](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.0/World-1-Map-Remix.mp4)

**[Watch the trailer · Wii map remix](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.0/World-1-Map-Remix-Mobile.mp4)** · **[Get World 1](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/tag/v0.1.0)** · **[Power-up guide](#any-item)** · **[Build or remix the code](docs/BUILDING.md)**

Play eight courses, ride Yoshi, freeze enemies and hunt for 24 Star Coins in a fan-made **New Super Mario Bros. 2 Gold Edition** mod. Follow the roaming Goomba, rescue Toad and look for the second exit in 1-3. The preview ends at the World 1 castle.

Choose **Wii Save** to play the new island. **3DS Save** opens the original Gold campaign. The two modes keep separate progress and Any Item settings.

The 60-second trailer opens with an orchestral arrangement of the Wii World 1 map theme. [Full HD](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.0/World-1-Map-Remix.mp4) · [Alternate cut with the original score](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.0/World-1-Trailer.mp4)

<p align="center"><img src="docs/media/island.jpg" alt="The World 1 route across the river" width="49%"> <img src="docs/media/crystal.jpg" alt="Ice Mario in the rotating crystal cave" width="49%"><br><img src="docs/media/yoshi.jpg" alt="Yoshi heading up to a Star Coin" width="49%"> <img src="docs/media/castle.jpg" alt="The castle gears above lava" width="49%"></p>

## Install on your 3DS

You need the **USA digital Gold Edition** installed (title ID `0004000000137E00`), [Luma3DS](https://github.com/LumaTeam/Luma3DS), [GodMode9](https://github.com/d0k3/GodMode9/releases/tag/v2.2.3) and **512 MiB free** on the SD card. Players do not need a Wii disc or Wii files. The standard cartridge and other regions use different versions of the game.

> **Already using a mod?** Back up your saves and move the entire `sd:/luma/titles/0004000000137E00` folder somewhere safe outside the active titles folder. This includes Wii Power-Ups. Leave `sd:/NSMB2-WiiSave.dat` at the SD root and keep a backup of it. The installer stops if the old mod folder is still there.

<a href="https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.0/World1-QR.png"><img src="3ds/World1-QR.png" width="294" height="294" alt="Scan in Universal-Updater to add the World 1 UniStore"></a>

1. In [Universal-Updater](https://universal-team.net/projects/universal-updater), open **Settings → Select UniStore → +**. Choose the QR scanner and scan the square above. This adds the mod's store.
2. Select **NSMB Wii 3DS - World 1 → Download World 1**. Wait for all five parts and the installer script to finish.
3. Power off. Hold **START** while powering on to open GodMode9. Choose **HOME → Scripts → World1**. Read the prompt and wait for **World 1 installed!**
4. Power off again. Hold **SELECT** while turning the console on. Check **Enable game patching** and press **START** to save. This also activates patches for other titles.
5. Open Gold. Choose **Wii Save** and an empty file for the opening. Existing files return to the map.

**Manual SD option** · [Download the installer ZIP](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.0/World1-0.1.0-3DS.zip) and [follow the SD instructions](installer/INSTALL.txt). The ZIP contains the same patch parts and script. You still run the script in GodMode9. The release contains no base game. The patches include adapted game resources.

## Any Item

[![Turning Any Item on and equipping Penguin on the touch screen](docs/media/any-item.gif)](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.0/Any-Item-Guide.mp4)

1. On **Choose a game**, highlight **Wii Save** or **3DS Save**. Press **X** or tap that row’s **Any Item** switch.
2. With **ON**, enter a course. Touch **Power-Ups** below the three Star Coin circles, then tap a power-up to equip it. Tapping outside the list closes it.
3. Choose **OFF** for the regular score panel. The switch only controls the touch menu. Normal item blocks still work, and enabling the menu leaves level entrances clear.

[Watch the 20-second guide](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.0/Any-Item-Guide.mp4) · [Map controls and troubleshooting](docs/PLAY.md)

## Release status

Version **0.1.0** is a World 1 preview. A fresh Azahar playthrough earned all 24 Star Coins with Any Item off. A cold restart preserved the file. We checked the installer against the GodMode9 patch reader. **Physical 3DS installation of this version is still unverified.** [Read the test notes](qa/WORLD_ONE.md) or [report a bug](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/issues).

## Source

The [World 1 preset](presets/world-one.json) lists the features. Try `python3 -B mod.py plan --only picker,spin` to inspect a smaller setup without any game files. The [build guide](docs/BUILDING.md) covers adding a module, compiling, checking hooks and packaging patches. Source builds use local game inputs. The separate [Wii Power-Ups project](https://github.com/lerouxarvelo-alt/nsmb2-wii-powerups) remains available on its own.

Original code is available under the [MIT License](LICENSE). [Credits](docs/CREDITS.md) cover tools and third-party material. This independent fan project has no affiliation with Nintendo. Nintendo retains ownership of its games, characters and assets.
