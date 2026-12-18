# World 1 input traces

These are controller inputs for a private Azahar test harness. Each profile has its own SD and NAND. The test template has already passed the stock first-launch prompts. Use the existing game and a verified overlay in the profile. Keep the personal SD and live saves out of this process.

The local runner accepts one line of controls at a time. A bare integer is idle time in ticks. Append buttons to hold them simultaneously, such as `14RXA` for Right, X and A for 14 ticks. `UDLR` are directions, `ABXY` are face buttons, `q` and `r` are the shoulder buttons, `s` is Select and `S` is Start. A `tap x y` uses five ticks down and four released on the 320 × 240 screen. A `pic name` marker requests a screenshot without advancing the game. The private log adds recording and diagnostic snapshot markers. There are no restores in the accepted sessions.

## Starting conditions

For a private reproduction, copy the named journal under `inputs/` in the separate verification directory to `azahar/sdmc/NSMB2-WiiSave.dat` **inside a new isolated test profile**. Files are named after their traces. A fresh trace starts without this journal. The tester plays the normal picker and chooses slot one. Navigation and launch time count toward the totals.

| Trace | Start and check |
| --- | --- |
| [opening](opening.txt) | Fresh file, let both sequences finish, enter 1-1. |
| [clear](clear.txt) | Fresh file, toggle Any Item off, skip twice, complete the route. |
| [restart](restart.txt) | Use the castle autosave. Check file load, castle flag and the World 1 limit. |
| [patrols](patrols.txt) | Earned 1-4 save. Fight all sizes with three clears per cooldown. |
| [retry](retry.txt) | Third patrol ready. Ground pound, lose, intercept and win. |
| [castle-loss](castle-loss.txt) | Same castle autosave. Deliberately lose the second encounter. |
| [castle-retry](castle-retry.txt) | Cold restart with the preceding loss. Cross the bridge to catch the patrol again. |
| [retry-after-castle](retry-after-castle.txt) | Additional older loss journal returning to 1-4 instead of 1-6. |
| [secret](secret.txt) | Earned 1-2 save. Take the secret exit, visit the cannon, play cards. |
| [hunt](hunt.txt), [hunt-equipped](hunt-equipped.txt) | Two secret-route files. Take one Propeller Mushroom from stock or keep the equipped suit. |
| [rescue](rescue.txt) | Earned tower request for 1-1. Reach the goal together and play 1-Up Blast. |
| [rescue-2](rescue-2.txt), [rescue-3](rescue-3.txt), [rescue-5](rescue-5.txt), [rescue-6](rescue-6.txt) | Selected pending requests on test copies. The rescue and goal are live gameplay. |
| [moving-cap](moving-cap.txt) | Use the same 1-5 request. Throw Toad onto the moving screw platform and watch it travel. |
| [star](star.txt), [red-sites](red-sites.txt), [star-sites](star-sites.txt) | Test regular and earned visits, spending, re-entry and independent stock. |
| [continue](continue.txt) | One-life test copy with a spent house. Lose the last life, select Continue and inspect the map. |

## Inspect a run

The ten lines of `clear.txt` stop at arrival, 1-1, 1-2, 1-3, tower, 1-4, encounter, 1-5, 1-6 and castle. The accepted route used 1,585 / 10,471 / 10,013 / 8,063 / 19,608 / 13,507 / 1,538 / 6,765 / 7,066 / 14,451 ticks. The ending markers correspond to the journal filenames. The starting marker has no course receipt.

[clear-swim](clear-swim.txt) and [clear-alt](clear-alt.txt) preserve previous complete routes for different timing. Those two are historical inputs. They do not count among the 21 accepted sessions for this ZIP. Around tick 4,023 of 1-4, check the fish before swimming upward. The main route uses four upward strokes. Variations in enemy movement can change the safe line. Check the checkpoint and pipe approach in 1-6 around tick 3,242. This recording ran right for 41 ticks before the jump. The release clear used an alternate jump sequence after the first hit in the castle to follow the boss to his next column. Check the second castle hit near tick 11,500 and the last magic projectile at tick 12,210. The patrol traces now approach the crossing from the intended side so the enemy can turn and step into the path. Re-run with corrected inputs in a fresh profile if a replay goes off course. Treat a completed input stream as a recording until the actual journals and pictures agree.

See [World 1 verification](../WORLD_ONE.md) for offline checks. The staged cases in `qa/cases.json` are a separate diagnostic suite.

## Rehearse a difficult jump separately

Keep an accepted run on its own profile. An Azahar checkpoint may contain absolute SD and NAND paths. A plain file copy can send writes to the original profile even when a second runner loads it. For the local desktop runner, start a separate disposable practice profile with an independent copy of the current test journal and the same verified overlay. The two profile paths must have equal byte length. The helper uses the existing zstd tool.

```sh
python3 -B qa/host/practice.py /path/qap001/playDuel.sav /path/qap002
```

Use `load playDuel` in the practice runner only. The helper verifies the profile paths, build manifests and compressed result, refuses to overwrite a file and changes only the profile names in the practice snapshot. Check that the original journal stayed unchanged before resuming. Send the chosen controller inputs to the main runner. Any restored run is practice and cannot serve as a full-route test.
