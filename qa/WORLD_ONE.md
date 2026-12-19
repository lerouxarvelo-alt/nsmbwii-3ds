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

The v0.1.2 installer uses one download and one BPM. An independent decoder and the GodMode9 2.2.3 patch reader reconstructed all 453 files from the matching Gold input. Every output matched the previous release byte for byte. The new encoding reduces the BPS operation count from 1,509,918 to 9,251, including 34,857 to 272 for `C03.bcstm`. These counts measure patch instructions. We do not yet have a hardware timing comparison.

The GodMode9 script passed 41 tests using the real parser and patch reader with simulated SD operations. Cases included a fresh install, an existing mod with extra files, cancellation, damaged input, backup name collisions, failed moves and rollback. Verification finished before the old mod moved. These tests cannot reproduce a physical power loss on FAT.

### Universal-Updater

The store has one download action. Its 92 MiB ZIP replaces six transfers totaling 125.5 MiB. A host check read the ZIP using libarchive and the C++ regular expression and suffix rules from Universal-Updater. It extracted only the versioned BPM and script, rejected twelve unrelated or unsafe names, and matched the two files inside the CIA. This check simulated the queue on a computer.

### FBI installation path

We installed [World 1 Setup](../installer/fbi) in an isolated Azahar 2127.1.1 profile with the v0.1.1 script, an old patch fixture and test mod and save files. We paused copying at 6%, resumed and watched the same bar continue through verification. At **Ready for GodMode9**, the two prepared files matched the CIA. The backup matched the old script. The earlier patch fixture, test mod and save stayed intact. A second run verified both prepared files and left the original backup in place. A clean source rebuild matched the ZIP, the embedded application, both RomFS files, the icon and the banner byte for byte. Only the CIA ticket and title metadata differed.

Host tests with address and undefined behavior sanitizers covered fresh installation, both previous scripts, reuse, conflicts, failures and restoration. Two desktop QR readers decoded both links across 36 trailer frames and scaled samples. Physical camera scans, the two on-console network routes and the complete GodMode9 installation on a 3DS still need testing for this version.

## Recheck the routes

```sh
python3 -B qa/test_replay.py
python3 -B qa/check_world_one.py
```

[Controller traces and initial conditions](world-one/README.md) are in the repository. The public [release record](release.json) includes timings, memory checks and results. Personal saves, private test journals, emulator states, captured memory, game packages and local logs are excluded. To check your own recordings, run `python3 -B qa/check_world_one.py --help` for the journal, event and session directories.

We counted successful runs separately from attempts. Some fixed input replays missed the fish approach in 1-4, a rescue in 1-3 or the boss’s second pillar. In the accepted run we adjusted the jumps for Larry’s column after the first hit. Results cover the paths tested. Other enemy motion, visual timing and physical hardware can differ.
