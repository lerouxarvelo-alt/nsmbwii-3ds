# Playing World 1

[Install the preview](../README.md#install-on-your-3ds) · [Watch the Any Item guide](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.0/Any-Item-Guide.mp4)

## Start a file

Open digital Gold. On **Choose a game**, use the D-pad to highlight a row. Press **X** or touch **Any Item** on that row to change its setting. Press **A** on **Wii Save**, then select an empty slot. **3DS Save** goes to your existing Gold files. The Wii file and switch settings live at `sd:/NSMB2-WiiSave.dat`. Keep that file when updating.

The opening and first map arrival can each be skipped with A, B, START or a tap. Release the button between skips.

## Controls

| Action | Input |
| --- | --- |
| Move and enter | On the map use the D-pad or tap an available stop. Press A or tap Play. |
| Look around | Hold SELECT and use the D-pad. Release SELECT to return. |
| Use map items | X opens Items on the map. This inventory is separate from the Any Item setting. |
| Coin Hunt | Press Y on the map when available. Use B to go back. |
| Pick a power-up | With Any Item on, tap Power-Ups in an ordinary course. Tap the item you want. |
| Spin or activate Propeller | Tap L or R. |
| Carry Toad | Release Toad from the marked block. With default controls, hold X or Y and tap L or R nearby. Keep holding Run to carry and release to throw. |
| Ride the screw in 1-5 | Tap a shoulder button on the screw. Jump off with A or B. |

From 1-4 the upper path reaches 1-5 and the lower path reaches 1-6. Once both routes are open you can take Left or Down from the castle. The secret route and cannon are in the preview. The journey stops within World 1.

## Troubleshooting

- **Universal-Updater finished and nothing appeared.** This route adds files to the SD card. Hold **START** before you press **POWER** on a fully powered-off console. Select **GodMode9** if Luma lists several tools. At the drive list press **HOME → Scripts… → World1**.
- **World1 is missing from Scripts.** In Universal-Updater, open **Settings → Select UniStore**, highlight **NSMB Wii 3DS - World 1**, press **START** to refresh and **A** to open. Look for **v0.1.2**. Choose **Download World 1** once and let the queue finish unpacking. If you used FBI, run the red flag app first. Both routes prepare `sd:/gm9/scripts/World1.gm9` and `sd:/gm9/in/World1/World1-0.1.2.bpm`.
- **START takes me to the normal HOME Menu.** Check for `sd:/luma/payloads/GodMode9.firm`. Follow the [GodMode9 setup guide](https://3ds.hacks.guide/godmode9-usage.html#updating-godmode9) if the payload is missing.
- **Which QR do I scan?** Use just one of the [two codes](../README.md#choose-one-download). In the trailer, pause at **0:50**. Scan the left code in Universal-Updater or the right one in FBI. Both routes finish in GodMode9.
- **I installed the CIA and only see a red flag.** Launch **World 1 Setup** and press **A**. After **Ready for GodMode9**, press **B** to exit. Power off and hold **START** while powering on. In GodMode9 use **HOME → Scripts → World1**. Launch Gold after installation.
- **Setup says a file already exists.** A file differs from this release. Back up and move the named file from `sd:/gm9/in/World1/` or, for the script, `sd:/gm9/scripts/`. Launch Setup again. Keep the rest of your GodMode9 folder intact.
- **GodMode9 looks like it is downloading again.** It is patching files locally. Keep power on even if the estimate jumps or the file name stays the same for a while. On v0.1.2, press **A** once at **Patch successfully applied** to continue to verification. Older versions show this prompt after each of five patches. Keep going until **World 1 installed!** If World 1 already works, there is no need to reinstall.
- **I see “Gold already has a Luma folder.”** That message comes from the original v0.1.0 script. Dismiss it with **A** and reboot. Refresh the store for **v0.1.2** and use [one download](../README.md#choose-one-download). GodMode9 will offer to back up the old Gold mod before activating the new folder. Keep your saves and old mod in place.
- **I have an older Gold mod or cheats.** The installer verifies the new files, backs up the whole previous Gold folder under `sd:/gm9/out/Gold-backup-<date>-<time>` and activates World 1. It keeps both saves in place. To switch back, follow [Rollback](../installer/INSTALL.txt).
- **FBI cannot download the CIA.** Check the connection and free space, or transfer the [CIA](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.2/World1-Setup-0.1.2.cia) to the SD card and install it from FBI's SD browser. You can also use Universal-Updater or the manual ZIP.
- **The package failed a check.** Wait for setup to finish before running GodMode9. If the patch is missing or damaged, refresh the store and retry **Download World 1**. The [manual ZIP](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.2/World1-0.1.2-3DS.zip) also works. Use its matching patch and script together. Keep any working mod in place.
- **The installed game is rejected.** Check the title and region. Do not bypass the file checks or rename another game to match this title ID.
- **I only see the old map.** Power off fully after enabling Luma game patching. Open the installed digital Gold title and select Wii Save. The 3DS Save entry intentionally keeps the original map.
- **I see Score.** Return to Choose a game and enable Any Item for the correct row. Try it during normal gameplay in 1-1. Special encounters and transitions may restrict input.
- **The game freezes.** Note the level, power-up, Any Item setting, last action and whether the music continued. If Luma offers a dump, save it. Report the steps and console model in an [issue](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/issues). Please keep your save, crash dump, keys and game files private.

## Remove or revert

Power off and move this mod's title folder off the active path. Restore the backup of your previous title folder if you made one. Keep the Wii save and Gold save. Changing Luma’s global patch switch affects other titles too.
