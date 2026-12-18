# World 1 verification

This preview targets USA digital Gold, title `0004000000137E00`. The campaign ends at the World 1 castle. The original campaign still uses the 3DS Save entry. All gameplay sessions here used disposable Azahar profiles in Old 3DS mode using the same verified 453-file overlay identified in [the release record](release.json). This revision still needs testing on a physical 3DS.

The map uses projected terrain and separate animation layers. The Wii reference and handheld recordings have different viewports. During a camera sweep, perspective, clouds and animation phases can differ. The survey uses Select and the D-pad, with travel options on the lower screen.

## What passed

* **Opening and return.** On a fresh file the opening played through the courtyard, chase and arrival. The camera came back to the first stop and 1-1 loaded. A separate run skipped the opening and arrival independently. The opening uses the facial work documented in [the movie renderer](../modules/cinema/RENDERING.md). The normal upper screen has only a few pixels per eye.
* **Course route.** From a fresh Wii file, one 93,067-tick session completed all eight regular courses, the first patrol encounter and 24 Star Coins. Any Item stayed off. No life was lost. The run paused to inspect screenshots and try inputs in a separate practice profile. The main session used no restore commands, relocated entrances or live save edits. Nine consecutive map commits end at the castle with 330,380 points, 19 lives, 61 coins and three mushrooms. A cold restart preserved the progress and the option bits. Right and the shoulder controls kept the player inside World 1.
* **Map events.** The tests cover the first flyover, escape from the tower, river crossing, both branches at 1-4, access to both normal and bonus houses, the castle flag and the return to the map. Another run took the alternate 1-3 goal, visited the cannon and earned card rewards. That route tests the secret flag and two Star Coins in 1-3. The main run covers all three. Both Coin Hunt runs earned all three challenge coins while keeping their own record separate from the 24 course coins.
* **Goombas.** The patrol circuit triggered the normal, medium and giant encounters with three course clears in between appearances. It earned nine mushrooms. A separate trace tested the giant ground-pound split and retry. After the main castle clear a deliberate loss saved the second encounter with 18 lives and three mushrooms. A new launch, interception and win produced six mushrooms, cleared the pending encounter and kept 24/24.
* **Toad.** 1-1 used a rescue request earned on an earlier tower clear. Private test copies selected the request and map stop for 1-2, 1-3, 1-5 and 1-6. The block was opened and the rescue played in each course. The 1-5 test kept Run held and used three shoulder presses on the screw. A separate throw test put Toad on the moving cap and brought him back up with it.
* **Houses.** The 1-1 rescue ended at 430, gave three lives and opened the green house. 1-Up Blast awarded two more. Separate tests used earned red and Star gifts at Start. The ordinary and bonus sites paid independently. A spent site blocked repeat entry. A one-life fixture tested Game Over and Continue, which restored the ordinary house and five lives with all 12 earned Star Coins intact.
* **Memory.** A check of ten map and nine course snapshots found no detached draw buffers. The largest contiguous map block stayed at 2,390,016 bytes. All nine active courses had their 2,097,152-byte area. Eight more visits to 1-5 showed the same amount of map memory after each return. The 21 main sessions and five additional runs have no unmapped memory or critical diagnostics. The check allows ordinary emulator service messages.


## Any Item regression

On the old build, fresh 1-1 captures showed loose items with Any Item on. The release version produced clear starts in both games. Tests covered switching with X, tapping the switch, choosing Ice or Penguin from the menu, the OFF score panel, and entering 1-5 with an existing reserve. We also checked that 3DS Save play left Wii progress intact. The regular level rewards and reserve are independent of the menu.

## Installer verification

The v0.1.1 release keeps the five v0.1.0 patches. Two local builds matched on all 453 overlay files. An independent decoder and the GodMode9 2.2.3 patch reader reconstructed those files from the matching Gold input.

The GodMode9 script passed 41 tests using the real parser and patch reader with simulated SD operations. Cases included a fresh install, an existing mod with extra files, cancellation, damaged parts, backup name collisions, failed moves and rollback. We checked that the script verifies the replacement before moving the old mod. These tests cannot reproduce a physical power loss on FAT.

### FBI installation path

We installed [World 1 Setup](../installer/fbi) in an isolated Azahar 2127.1.1 profile. The original app was tested for pause and resume on Old 3DS and repeat runs on New 3DS. In Old 3DS mode, we installed v0.1.1 over v0.1.0 with all six older files and a test mod and save present. The app reused the five parts, backed up the old script and reached **Ready for GodMode9**. We repeated setup with an empty gm9 directory and verified all six files by SHA-256. The test mod and save remained intact in both runs.

The host tests passed with address and undefined behavior sanitizers. We verified the CIA contains only the five expected patches and script in RomFS. Two desktop QR readers decoded the FBI and Universal-Updater URLs at four sizes. A physical 3DS camera scan, FBI network transfer and end-to-end upgrade in GodMode9 remain unverified.

## Recheck the routes

```sh
python3 -B qa/test_replay.py
python3 -B qa/check_world_one.py
```

[Controller traces and initial conditions](world-one/README.md) are in the repository. The public [release record](release.json) includes timings, memory checks and results. Personal saves, private test journals, emulator states, captured memory, game packages and local logs are excluded. To check your own recordings, run `python3 -B qa/check_world_one.py --help` for the journal, event and session directories.

We counted successful runs separately from attempts. Some fixed input replays missed the fish approach in 1-4, a rescue in 1-3 or the boss’s second pillar. In the accepted run we adjusted the jumps for Larry’s column after the first hit. Results cover the paths tested. Other enemy motion, visual timing and physical hardware can differ.
