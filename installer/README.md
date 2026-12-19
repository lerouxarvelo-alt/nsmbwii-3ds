# World 1 patch builder

Players [choose one download](../README.md#choose-one-download). Universal-Updater fetches the same ZIP as the manual install. [World 1 Setup for FBI](fbi) embeds the same patch and script in one CIA. Both prepare the SD card for one offline GodMode9 patch. Players need USA digital Gold and no Wii files. See [SD instructions and rollback](INSTALL.txt).

## Build a release candidate

Maintainers need Python 3.9 or later, a local **decrypted USA Gold CXI**, and a completed World 1 overlay with its original `build.json`. Creating the overlay separately requires the developer inputs described by the game project. Run from the repository root with the checked QR pair in `3ds/`.

```sh
python3 -B installer/test.py
python3 -B installer/world1.py --game "$USA_GOLD_CXI" --overlay "$WORLD_1_BUILD" --out "$NEW_FOLDER"
```

Use a new output directory outside the repository and the game build. The builder rejects the wrong title, unexpected file names and types, symlinks, debug builds, save overrides, missing files and inconsistent hashes. Only package a trusted, independently checked build. The builder reads hashes from the build itself. An edited manifest cannot establish a build's provenance.

- `3ds/` contains the Universal-Updater QR in PNG and SVG, the store and the script.
- `release/` contains the BPM and script for building the CIA, the store QR, the ZIP and build checksums. Publish the ZIP and CIA as the two alternative installers. Keep the separate BPM and script in the build directory. Generate release checksums from the final assets.
- `report.json` records the source and destination hashes, patch layout and sizes. Keep it outside the player package.

`world1.py` pins the version, store revision and release metadata. Update them together. Pin the new patch and script in [fbi/files.sha256](fbi/files.sha256) before building the CIA. For a fork, update the store QR to your raw `main/3ds/World1.unistore` URL and the FBI QR to your direct CIA URL. The builder runs offline.

## How it works

The single BPM makes folders and applies BPS modifications. The [GodMode9 2.2.3 reader](https://github.com/d0k3/GodMode9/blob/v2.2.3/arm9/source/game/bps.c) expects a source with the same path. The script stages verified Gold files under the target names in a temporary SD folder. Each BPS stream reuses source data. New resources use format-compatible Gold inputs when possible, such as Fire Flower for item models and a native BCSTM for converted audio. For assets unique to this campaign the patch can supply most of the bytes, including adapted graphics and sound. Original content remains the property of its owners.

A second decoder reconstructs every output from the patch and Gold, then checks the CRCs, SHA-256 digests and exact bytes against the overlay. It rejects direct file additions. The manual archive has a fixed member list and timestamps. The console script checks the downloaded patch, original game inputs and every final file before moving a single folder into the vacant Luma title path. With an existing Gold overlay, the script asks before installation, verifies all 453 files and moves the previous folder to a dated backup before activation. It verifies both sides of each move. If activation fails with the destination vacant, it attempts to restore the previous folder. Both saves remain in place. See [recovery instructions](INSTALL.txt).

## Compatibility checks

GodMode9 [defines the script buffer](https://github.com/d0k3/GodMode9/blob/v2.2.3/arm9/source/utils/scripting.h#L5) in terms of its [1 MiB standard buffer](https://github.com/d0k3/GodMode9/blob/v2.2.3/common/common.h#L65). The [script runner](https://github.com/d0k3/GodMode9/blob/v2.2.3/arm9/source/utils/scripting.c#L2145-L2317) parses successive lines until the file ends. The packager budgets 128 KiB and limits each line to 239 ASCII characters. The encoder caps the complete patch at 176 MiB. Oversize output fails the build. Each file retains a source match. Long padding runs, repeated sequences and larger literal reads reduce the number of tiny copy operations. Small encoded entries go first to keep seeks short when the reader reopens the patch on FAT.

The [Universal-Updater 3.4.1 queue](https://github.com/Universal-Team/Universal-Updater/blob/v3.4.1/source/utils/queueSystem.cpp#L107-L187) runs one download, one extraction and one removal of the temporary ZIP. Revision 3 shows the reminder before queuing. The [extractor](https://github.com/Universal-Team/Universal-Updater/blob/v3.4.1/source/utils/extract.cpp#L41-L149) appends the unmatched path suffix to its output directory. The store matches only the `gm9/` prefix of two exact member names. The ZIP places the script last. The versioned BPM identifies the install because previous versions used the same script name.

`test.py` uses synthetic data to check single-patch reconstruction, compression of repeated data, a strict size limit, missing or damaged files, wrong inputs, unauthorized names, path handling, script integrity and the exact download and extraction sequence. See the [test record](../qa/WORLD_ONE.md#installer-verification) for release checks and hardware limits.
