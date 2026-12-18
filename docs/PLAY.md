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

- **The QR opens text on my phone.** Scan inside Universal-Updater on the 3DS. The code points to a UniStore file. It is not a CIA or an FBI download.
- **The installer says the folder exists.** Back up and move the entire old Gold title folder away from `sd:/luma/titles/0004000000137E00`, including any older Power-Ups overlay. This preview already includes the power-ups. Merging the folders can leave obsolete files active.
- **A part failed to download or verify.** Let the queue finish. If a part is missing, download the full matching release again. The [manual ZIP](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.0/World1-0.1.0-3DS.zip) works without the QR. Merge the extracted gm9 folder with the SD card’s gm9 folder, then run the installer.
- **The installed game is rejected.** Check the title and region. Do not bypass the file checks or rename another game to match this title ID.
- **I only see the old map.** Power off fully after enabling Luma game patching. Open the installed digital Gold title and select Wii Save. The 3DS Save entry intentionally keeps the original map.
- **I see Score.** Return to Choose a game and enable Any Item for the correct row. Try it during normal gameplay in 1-1. Special encounters and transitions may restrict input.
- **The game freezes.** Note the level, power-up, Any Item setting, last action and whether the music continued. If Luma offers a dump, save it. Report the steps and console model in an [issue](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/issues). Please keep your save, crash dump, keys and game files private.

## Remove or revert

Power off and move this mod's title folder off the active path. Restore the backup of your previous title folder if you made one. Keep the Wii save and Gold save. Changing Luma’s global patch switch affects other titles too.
