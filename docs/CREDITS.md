# Credits and file ownership

The project’s original C, C++, Python, JavaScript, installer script and documentation are available under the [MIT License](../LICENSE). Contributors keep their own copyright. Referenced tools and third-party projects retain their respective licenses.

## Build dependencies

- **Gimzie and SMBNext contributors** maintain [nsmb2-headers](https://github.com/SMBNext/nsmb2-headers/tree/c4ad331052eb1014b6d442f5162d4e8815f0e811). The local build uses its class definitions, loader, service assembly and symbol addresses. Its [MIT notice](SMBNext-LICENSE.txt) is preserved here.
- [RicBent’s Magwi](https://github.com/RicBent/magwi) and the [Arm GNU Toolchain](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads) build and link the 3DS code.
- [resvg-js](https://github.com/thx/resvg-js) renders the project’s vector art.
- [Unicorn](https://www.unicorn-engine.org/) executes optional ARM fixtures. The World 1 release was tested in [Azahar](https://github.com/azahar-emu/azahar) and targets [Luma3DS](https://github.com/LumaTeam/Luma3DS) on hardware.

## Behavior and file-format references

The [NSMBW Community](https://github.com/NSMBW-Community/NSMBW-Decomp) documented Wii behavior that informed the 3DS implementation. Useful starting points include [iceballs](https://github.com/NSMBW-Community/NSMBW-Decomp/blob/e382c90641b0942776cde41cd485052cbef24d12/source/dol/bases/d_a_iceball.cpp#L362-L456), [ice blocks](https://github.com/NSMBW-Community/NSMBW-Decomp/blob/e382c90641b0942776cde41cd485052cbef24d12/source/dol/bases/d_a_ice.cpp#L1489-L1947), [lifting](https://github.com/NSMBW-Community/NSMBW-Decomp/blob/e382c90641b0942776cde41cd485052cbef24d12/source/dol/bases/d_a_player.cpp#L3025-L3095), [sliding](https://github.com/NSMBW-Community/NSMBW-Decomp/blob/e382c90641b0942776cde41cd485052cbef24d12/source/dol/bases/d_a_player.cpp#L1655-L1917) and [flight](https://github.com/NSMBW-Community/NSMBW-Decomp/blob/e382c90641b0942776cde41cd485052cbef24d12/source/dol/bases/d_a_player.cpp#L7419-L7626).

[BerryBush’s animation formats](https://github.com/hayden0729/berrybush/blob/master/berrybush/wii/animation.py) and [BrawlCrate’s channel flags](https://github.com/soopercool101/BrawlCrate/blob/master/BrawlLib/Wii/Models/AnimationCode.cs) helped cross-check the curve reader.

## 3DS installer

[Universal-Updater](https://github.com/Universal-Team/Universal-Updater) downloads the patch and script. [GodMode9](https://github.com/d0k3/GodMode9) reads the installed game and applies the BPM. Its [v2.2.3 patch reader](https://github.com/d0k3/GodMode9/blob/v2.2.3/arm9/source/game/bps.c) served as a compatibility reference. [Luma3DS](https://github.com/LumaTeam/Luma3DS) loads the resulting overlay. These programs remain separate from this release.

The optional World 1 Setup app uses [devkitARM](https://devkitpro.org/) and [libctru](https://github.com/devkitPro/libctru/tree/v2.7.0). [makerom](https://github.com/3DSGuy/Project_CTR) packages the CIA. [bannertool](https://github.com/carstene1ns/3ds-bannertool) by Steveice10 and carstene1ns packages the original HOME artwork and chime ([license](../installer/fbi/bannertool-LICENSE.txt)). [FBI](https://github.com/Steveice10/FBI) installs the helper. The helper source is [here](../installer/fbi).

## Game files

Nintendo owns the original games and their characters and assets. This project is independent and unofficial. Its MIT license covers the project’s contributions. It grants no rights to Nintendo content. The public source tree contains the code for building the mod. The separate player patch carries the changes, including adapted models, textures, animations and audio. It requires a matching installed USA Gold game. The installer reconstructs the patched files on the player's SD card. Keep game dumps, extracted archives, converted build inputs and the finished overlay private.

## World 1 trailer

The trailer and Any Item guide use gameplay captured in Azahar. The sound effects come from the game.

*Island Overture*, the map mix, arranges the Wii World 1 map theme for the opening and closing shots. It combines that tune with *Cloudstep Parade*, the original 144 BPM orchestral score for the trailer. The arrangement uses 31 programmed parts. The underlying Wii theme belongs to its original rights holders. The alternate cut uses *Cloudstep Parade* throughout, and the shorter guide features a pizzicato variation called *Any Item*.
