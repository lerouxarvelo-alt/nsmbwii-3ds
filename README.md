# New Super Mario Bros. Wii — 3DS Edition

*The Wii adventure. Now in your pocket.*

[![New Super Mario Bros. Wii — 3DS Edition — World 1 Release Trailer. Select the poster for the 1080p60 video.](docs/media/world-1-3ds-edition.jpg)](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.1/World-1-Release-Trailer.mp4)

**World 1 Release Trailer** · 60 seconds · [1080p60 · 95 MiB](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.1/World-1-Release-Trailer.mp4) · [720p60 · 26 MiB](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.1/World-1-Release-Trailer-Mobile.mp4)

Pause at **0:50** to scan. **Universal-Updater** is on the left and **FBI** is on the right.

**[Get World 1](#install-on-your-3ds)** · [Release files](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/tag/v0.1.1) · **[Power-up guide](#any-item)** · **[Build or remix the code](docs/BUILDING.md)**

Play eight courses, ride Yoshi, freeze enemies and hunt for 24 Star Coins in a fan-made **New Super Mario Bros. 2 Gold Edition** mod. Follow the roaming Goomba, rescue Toad and look for the second exit in 1-3. The preview ends at the World 1 castle.

Choose **Wii Save** to play the new island. **3DS Save** opens the original Gold campaign. The two modes keep separate progress and Any Item settings.

<p align="center"><img src="docs/media/island.jpg" alt="The World 1 route across the river" width="49%"> <img src="docs/media/crystal.jpg" alt="Ice Mario in the rotating crystal cave" width="49%"><br><img src="docs/media/yoshi.jpg" alt="Yoshi heading up to a Star Coin" width="49%"> <img src="docs/media/castle.jpg" alt="The castle gears above lava" width="49%"></p>

## Install on your 3DS

You need the **USA digital Gold Edition of New Super Mario Bros. 2** (title ID `0004000000137E00`), [Luma3DS](https://github.com/LumaTeam/Luma3DS) and [GodMode9](https://github.com/d0k3/GodMode9/releases/tag/v2.2.3). The standard cartridge and other regions use different game files. You don't need any Wii files.

> **Already downloaded the five World 1 parts?** In Universal-Updater, open **Settings → Select UniStore**, highlight **NSMB Wii 3DS - World 1** and press **START** to refresh. Open the store with **A**. Look for **v0.1.1** and choose **Update installer only** (about 100 KB). Then follow **Finish in GodMode9** below. This fixes the “Gold already has a Luma folder” message.

You can do the whole install on the 3DS. No FTPD, computer or SD card reader required. Both downloads use the same patches. GodMode9 applies them to your own installed game.

### Choose one download

Click either QR to enlarge it.

| Universal-Updater | FBI |
| :---: | :---: |
| [<img src="3ds/World1-QR.png" alt="Universal-Updater UniStore QR" width="245" height="245">](https://raw.githubusercontent.com/lerouxarvelo-alt/nsmbwii-3ds/main/3ds/World1-QR.png) | [<img src="3ds/World1-FBI-QR.png" alt="FBI QR for the World 1 Setup CIA" width="245" height="245">](https://raw.githubusercontent.com/lerouxarvelo-alt/nsmbwii-3ds/main/3ds/World1-FBI-QR.png) |
| Allow 512 MiB free | Allow 768 MiB free |

**Universal-Updater** · Open **Settings → Select UniStore → +** and use the QR scanner. Select **NSMB Wii 3DS - World 1 → Download World 1**. Wait for all five parts and the script. **No new HOME Menu icon appears.** Continue in GodMode9 below.

**FBI** · Open **Remote Install → Scan QR Code** and confirm **World 1 Setup**. Open the new red flag icon on the HOME Menu. Press **A** to prepare the SD card. Wait for **Ready for GodMode9**, then press **B** to exit. The app contains the patches and script. You still play through Gold.

[Download the Setup CIA · 127 MiB](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.1/World1-Setup-0.1.1.cia) · [Checksums](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.1/SHA256SUMS.txt) · [Manual SD ZIP](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.1/World1-0.1.1-3DS.zip) · [SD instructions and rollback](installer/INSTALL.txt)

### Finish in GodMode9

1. Turn the 3DS fully off. Hold **START** first, then tap **POWER**. Keep holding START until a menu appears. If Luma3DS lists several tools, choose **GodMode9** and press **A**.
2. At the list of drives, press the **HOME** button. Choose **Scripts… → World1** with **A**. Press **A** to confirm. If you have an older Gold mod, the prompt shows where it will be backed up. Keep the power on until you see **World 1 installed!**
3. Power off again. Hold **SELECT** while powering on, check **Enable game patching** in Luma3DS, then press **START** to save. This also enables patches for other titles.
4. Launch **Gold Edition → Wii Save**. Select an empty slot for the opening or continue from the map.

**What happens to my old mod?** The installer verifies all 453 new files before moving the entire previous Gold mod folder, including any cheats, to `sd:/gm9/out/Gold-backup-<date>-<time>`. It keeps the two mods separate. Your Gold save and `sd:/NSMB2-WiiSave.dat` stay in place. The mod backup does not include either save.

The release includes patches with adapted game resources and requires the installed base game. [Troubleshooting](docs/PLAY.md#troubleshooting) · [Setup app source and tests](installer/fbi)

## Any Item

[![Turning Any Item on and equipping Penguin on the touch screen](docs/media/any-item.gif)](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.0/Any-Item-Guide.mp4)

1. On **Choose a game**, highlight **Wii Save** or **3DS Save**. Press **X** or tap that row’s **Any Item** switch.
2. With **ON**, enter a course. Touch **Power-Ups** below the three Star Coin circles, then tap a power-up to equip it. Tapping outside the list closes it.
3. Choose **OFF** for the regular score panel. The switch only controls the touch menu. Normal item blocks still work, and enabling the menu leaves level entrances clear.

[Watch the 20-second guide](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.0/Any-Item-Guide.mp4) · [Map controls and troubleshooting](docs/PLAY.md)

## Release status

Version **0.1.1** adds automatic mod backups to the installer. World 1 gameplay is unchanged. A fresh Azahar playthrough earned all 24 Star Coins with Any Item off. A cold restart preserved the file. We checked the installer against the GodMode9 patch reader. We also tested the FBI setup app in Azahar. **The FBI scan and complete GodMode9 installation still need a physical 3DS test.** [Read the test notes](qa/WORLD_ONE.md) or [report a bug](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/issues).

## Source

The [World 1 preset](presets/world-one.json) lists the features. Try `python3 -B mod.py plan --only picker,spin` to inspect a smaller setup without any game files. The [build guide](docs/BUILDING.md) covers adding a module, compiling, checking hooks and packaging patches. Source builds use local game inputs. The separate [Wii Power-Ups project](https://github.com/lerouxarvelo-alt/nsmb2-wii-powerups) remains available on its own.

Original code is available under the [MIT License](LICENSE). [Credits](docs/CREDITS.md) cover tools and third-party material. This independent fan project has no affiliation with Nintendo. Nintendo retains ownership of its games, characters and assets.
