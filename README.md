# New Super Mario Bros. Wii — 3DS Edition

*The Wii adventure. Now in your pocket.*

[![New Super Mario Bros. Wii — 3DS Edition — World 1 Release Trailer. Select the poster for the 1080p60 video.](docs/media/world-1-3ds-edition.jpg)](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.2/World-1-Release-Trailer.mp4)

**World 1 Release Trailer** · 60 seconds · [1080p60 · 95 MiB](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.2/World-1-Release-Trailer.mp4) · [720p60 · 26 MiB](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.2/World-1-Release-Trailer-Mobile.mp4)

Pause at **0:50** to scan. **Universal-Updater** is on the left and **FBI** is on the right.

**[Get World 1](#install-on-your-3ds)** · [Release files](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/tag/v0.1.2) · **[Power-up guide](#any-item)** · **[Build or remix the code](docs/BUILDING.md)**

Play eight courses, ride Yoshi, freeze enemies and hunt for 24 Star Coins in a fan-made **New Super Mario Bros. 2 Gold Edition** mod. Follow the roaming Goomba, rescue Toad and look for the second exit in 1-3. The preview ends at the World 1 castle.

Choose **Wii Save** to play the new island. **3DS Save** opens the original Gold campaign. The two modes keep separate progress and Any Item settings.

<p align="center"><img src="docs/media/island.jpg" alt="The World 1 route across the river" width="49%"> <img src="docs/media/crystal.jpg" alt="Ice Mario in the rotating crystal cave" width="49%"><br><img src="docs/media/yoshi.jpg" alt="Yoshi heading up to a Star Coin" width="49%"> <img src="docs/media/castle.jpg" alt="The castle gears above lava" width="49%"></p>

## Install on your 3DS

You need the **USA digital Gold Edition of New Super Mario Bros. 2** (title ID `0004000000137E00`), [Luma3DS](https://github.com/LumaTeam/Luma3DS) and [GodMode9](https://github.com/d0k3/GodMode9/releases/tag/v2.2.3). The standard cartridge and other regions use different game files. You don't need any Wii files.

### Choose one download

**Scan one QR code.** Both routes include the entire mod. You can finish on the 3DS without FTPD, a computer or an SD reader. Click a code to enlarge it.

> **Already installing?** Let GodMode9 finish. A file name and percentage on its screen mean it is working from the SD card. If v0.1.1 is already running, keep it. The gameplay files are identical.

| Universal-Updater | FBI |
| :---: | :---: |
| [<img src="3ds/World1-QR.png" alt="Universal-Updater UniStore QR" width="245" height="245">](https://raw.githubusercontent.com/lerouxarvelo-alt/nsmbwii-3ds/main/3ds/World1-QR.png) | [<img src="3ds/World1-FBI-QR.png" alt="FBI QR for the World 1 Setup CIA" width="245" height="245">](https://raw.githubusercontent.com/lerouxarvelo-alt/nsmbwii-3ds/main/3ds/World1-FBI-QR.png) |
| 92 MiB download · Allow 512 MiB free | 128 MiB download · Allow 768 MiB free |

**Universal-Updater** · Open **Settings → Select UniStore → +** and scan the left code. Choose **NSMB Wii 3DS - World 1 → Download World 1**. Wait for the ZIP to unpack. This adds files to the SD card without adding a HOME Menu icon. If the store shows an older version, highlight the store in Select UniStore and press **START** to refresh.

**FBI** · Open **Remote Install → Scan QR Code** and scan the right code. Confirm **World 1 Setup**. Open the red flag icon on the HOME Menu and press **A**. One bar covers copying and verification. At **Ready for GodMode9**, press **B** to exit.

### Finish in GodMode9

1. Power off. Hold **START** while powering on. Choose **GodMode9** if a boot menu appears.
2. At the drive list press **HOME → Scripts… → World1**. Press **A** to confirm the installation and any mod backup. Keep the power on.
3. The patch runs offline. Large files can take time. Press **A** at **Patch successfully applied** and wait for **World 1 installed!** while GodMode9 checks all 453 files.
4. Power off. Hold **SELECT** while powering on, check **Enable game patching** in Luma3DS and press **START** to save. This also enables other installed game patches.
5. Launch **Gold Edition → Wii Save**. Choose an empty slot for the opening or continue from the map.

<details>
<summary>Manual SD install and checksums</summary>

For a manual install, extract [one ZIP](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.2/World1-0.1.2-3DS.zip) onto your SD card and follow [the SD instructions](installer/INSTALL.txt). The ZIP is the same package Universal-Updater downloads. For a manual FBI install, use the [Setup CIA](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.2/World1-Setup-0.1.2.cia) instead. [SHA-256 checksums](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.2/SHA256SUMS.txt)

</details>

**What happens to my old mod?** The installer verifies all 453 new files before moving the entire previous Gold mod folder, including any cheats, to `sd:/gm9/out/Gold-backup-<date>-<time>`. It keeps the two mods separate. Your Gold save and `sd:/NSMB2-WiiSave.dat` stay in place. The mod backup does not include either save.

The patch includes adapted game resources and requires the installed base game. [Troubleshooting](docs/PLAY.md#troubleshooting) · [Setup app source and tests](installer/fbi)

## Any Item

[![Turning Any Item on and equipping Penguin on the touch screen](docs/media/any-item.gif)](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.0/Any-Item-Guide.mp4)

1. On **Choose a game**, highlight **Wii Save** or **3DS Save**. Press **X** or tap that row’s **Any Item** switch.
2. With **ON**, enter a course. Touch **Power-Ups** below the three Star Coin circles, then tap a power-up to equip it. Tapping outside the list closes it.
3. Choose **OFF** for the regular score panel. The switch only controls the touch menu. Normal item blocks still work, and enabling the menu leaves level entrances clear.

[Watch the 20-second guide](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.0/Any-Item-Guide.mp4) · [Map controls and troubleshooting](docs/PLAY.md)

## Release status

**v0.1.2** combines five patch passes into one. It keeps the automatic backup and changes no gameplay. Both download paths produced identical files in local tests. We verified all 453 outputs and ran the FBI setup app in Azahar. A fresh playthrough of this build in Azahar earned all 24 Star Coins with Any Item off and kept the save after a cold restart. **The new installer still needs a full run on a physical 3DS.** [Read the test notes](qa/WORLD_ONE.md) or [report a bug](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/issues).

## Source

The [World 1 preset](presets/world-one.json) lists the features. Try `python3 -B mod.py plan --only picker,spin` to inspect a smaller setup without any game files. The [build guide](docs/BUILDING.md) covers adding a module, compiling, checking hooks and packaging patches. Source builds use local game inputs. The separate [Wii Power-Ups project](https://github.com/lerouxarvelo-alt/nsmb2-wii-powerups) remains available on its own.

Original code is available under the [MIT License](LICENSE). [Credits](docs/CREDITS.md) cover tools and third-party material. This independent fan project has no affiliation with Nintendo. Nintendo retains ownership of its games, characters and assets.
