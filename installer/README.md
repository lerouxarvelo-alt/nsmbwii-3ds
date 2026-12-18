# World 1 patch builder

Players can [choose Universal-Updater, FBI or a manual SD download](../README.md#install-on-your-3ds). All three methods prepare the same five parts and script. GodMode9 applies the patches to a verified copy of the installed USA digital Gold Edition. Players need no Wii files.

The [FBI setup app](fbi) is built separately from the six verified outputs in `release/`. Its QR points to the CIA. The original QR in this patch builder points to the UniStore. See [the SD instructions](INSTALL.txt) for the ZIP and rollback steps.

## Build a release candidate

Maintainers need Python 3.9 or later, a local **decrypted USA Gold CXI**, and a completed World 1 overlay with its original `build.json`. Creating the overlay separately requires the developer inputs described by the game project. Run from the repository root with the checked QR pair in `3ds/`.

```sh
python3 -B installer/test.py
python3 -B installer/world1.py --game "$USA_GOLD_CXI" --overlay "$WORLD_1_BUILD" --out "$NEW_FOLDER"
```

Use a new output directory outside the repository and the game build. The builder rejects the wrong title, unexpected file names and types, symlinks, debug builds, save overrides, missing files and inconsistent hashes. Only package a trusted, independently checked build. The builder reads hashes from the build itself. An edited manifest cannot establish a build's provenance.

- `3ds/` contains the two QR images, the store and the readable script for the repository.
- `release/` contains the individual patch parts, script, PNG, manual SD ZIP and SHA-256 list for a release. Review the results before publishing.
- `report.json` is a local check record with the source and destination hash for each patch action. Keep it outside the player package.

`world1.py` pins the repository, version, revision and release metadata. Update these together for new releases. The 0.1.1 installer reuses all five 0.1.0 patch parts by name and digest. The second UniStore download action updates just the script. For a fork, regenerate the store QR for the raw `main/3ds/World1.unistore` URL and the FBI QR for the direct CIA URL. The builder never contacts a server or publishes files.

## How it works

Each BPM only makes folders and applies BPS modifications. The [GodMode9 2.2.3 reader](https://github.com/d0k3/GodMode9/blob/v2.2.3/arm9/source/game/bps.c) expects a source with the same path. The script stages verified Gold files under the target names in a temporary SD folder. Each BPS stream reuses source data. New resources use format-compatible Gold inputs when possible, such as Fire Flower for item models and a native BCSTM for converted audio. For assets unique to this campaign the patch can supply most of the bytes, including adapted graphics and sound. The patches are not asset-free. Original content remains the property of its owners.

A second decoder reconstructs every output from the patches and Gold, then checks the CRCs, SHA-256 digests and exact bytes against the overlay. It rejects direct file additions. The manual archive has a fixed member list and timestamps. The console script checks all download parts, original game inputs and every final file before moving a single folder into the vacant Luma title path. With an existing Gold overlay, the script asks before installation, verifies all 453 files and moves the previous folder to a dated backup before activation. It verifies both sides of each move. If activation fails with the destination vacant, it attempts to restore the previous folder. Both saves remain in place. See [recovery instructions](INSTALL.txt).

## Compatibility checks

GodMode9 [defines the script buffer](https://github.com/d0k3/GodMode9/blob/v2.2.3/arm9/source/utils/scripting.h#L5) in terms of its [1 MiB standard buffer](https://github.com/d0k3/GodMode9/blob/v2.2.3/common/common.h#L65). The [script runner](https://github.com/d0k3/GodMode9/blob/v2.2.3/arm9/source/utils/scripting.c#L2145-L2317) parses successive lines until the file ends. The packager budgets 128 KiB and limits each line to 239 ASCII characters. The [Universal-Updater 3.4.1 queue](https://github.com/Universal-Team/Universal-Updater/blob/v3.4.1/source/utils/queueSystem.cpp#L107-L287) creates directories and downloads files. Revision 2 shows the [installation reminder before queueing](https://github.com/Universal-Team/Universal-Updater/blob/v3.4.1/source/menu/downList.cpp#L252-L264). A prompt in the queue can leave the transfer [waiting for input](https://github.com/Universal-Team/Universal-Updater/blob/v3.4.1/source/menu/queueMenu.cpp#L311-L326). Its [download routine](https://github.com/Universal-Team/Universal-Updater/blob/v3.4.1/source/utils/download.cpp#L69-L241) streams to SD. Each part stays within 32 MiB.

`test.py` uses synthetic data. It checks multi-part reconstruction, missing or damaged parts, wrong inputs, unauthorized names, symlinks, unexpected content, direct-file rejection and installer paths. Local tests cannot confirm a physical 3DS install or network access. For a release, test the QR on hardware with a backed-up SD and check the ZIP independently.
