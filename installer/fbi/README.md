# World 1 Setup for FBI

[Download World 1 Setup 0.1.2](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.2/World1-Setup-0.1.2.cia) · [3DS install guide](../../README.md#install-on-your-3ds) · [Checksums](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.2/SHA256SUMS.txt)

**FBI downloads one CIA.** It includes the World 1 patch and the GodMode9 script. Once FBI finishes, all remaining steps work offline on your 3DS. You need USA digital Gold, Luma3DS and GodMode9.

1. Open **World 1 Setup** from the HOME Menu. Leave **512 MiB free** on the SD card after installing the app.
2. Press **A** to prepare the SD card. The same progress bar tracks copying and verification. Press **B** to pause and **A** to continue from the same point.
3. At **Ready for GodMode9**, exit Setup and power off. Hold **START** as you power on. Choose **GodMode9** if the boot menu appears.
4. In GodMode9, press **HOME** and choose **Scripts → World1**. Follow the prompts to finish. If a Gold mod is already active, review the backup prompt before proceeding.

<p><img src="start.png" width="300" alt="World 1 Setup 0.1.2 with A to prepare the SD card"><img src="ready.png" width="300" alt="Ready for GodMode9. Hold START while powering on, then choose HOME, Scripts, World1."></p>

## Files and recovery

Setup checks for conflicts and available space, then prepares two files.

- `sd:/gm9/in/World1/World1-0.1.2.bpm` contains the patch.
- `sd:/gm9/scripts/World1.gm9` appears in the GodMode9 Scripts menu.

Setup reuses a file only after checking its length and SHA-256. It writes each new file to a fresh temporary path, closes it and checks the SD copy before moving it into place. The script goes last. Setup leaves old patch files, active Luma mods and saves alone. Only GodMode9 reads the installed Gold files and applies the patch.

**Upgrading from 0.1.0 or 0.1.1** works on the console. Setup recognizes either original script by length and SHA-256. It verifies the replacement first, then moves the old script to the first free backup name in `sd:/gm9/in/World1/`, such as `World1-0.1.1.gm9.bak00`. If activation fails, Setup tries to restore the original without overwriting anything. Unknown files at either destination stop setup. Back up and move the conflicting file before retrying.

If you exit while paused, the unfinished copy is discarded. A later run reuses finished files after verifying them. A power cut may leave a `.tmpNN` file. Setup skips it on the next run. After a successful install, you can remove the World 1 patch, script and leftover World 1 temporary files. Keep your backups and both saves.

Removing **World 1 Setup** removes only the utility. To disable the mod, follow the [rollback instructions](../INSTALL.txt). The helper uses title ID `000400000E721F00`. The game keeps title ID `0004000000137E00`.

## Build the CIA

Use a POSIX shell with Python 3.9 or later, a host C compiler, [devkitARM and libctru](https://devkitpro.org/wiki/Getting_Started), [makerom](https://github.com/3DSGuy/Project_CTR/releases/tag/makerom-v0.19.0) and [bannertool](https://github.com/carstene1ns/3ds-bannertool/releases/tag/1.2.3). Set `DEVKITPRO` and `DEVKITARM` to the SDK and toolchain directories. Put the host tools on PATH. An optional `W1_ARM_CC` can select a compiler wrapper.

From the repository root, set `PARTS` to a directory containing the patch and script listed in [files.sha256](files.sha256). Use the matching [patch builder](../README.md) outputs or files extracted from the [release CIA](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.2/World1-Setup-0.1.2.cia). Choose a fresh output directory.

```sh
python3 -B installer/fbi/test.py "$PARTS"
python3 -B installer/fbi/build.py "$PARTS" /tmp/world1-setup-build
```

The builder limits the BPM to 180 MiB, checks both input digests, generates the HOME Menu art and chime, compiles the app and checks the CIA title IDs. The output is `World1-Setup-0.1.2.cia`. The build runs offline. Even with the same tools, rebuilding can produce different CIA ticket and title metadata. Use the release checksum to verify the published download only. Compare the embedded files with the pinned hashes using [ctrtool](https://github.com/3DSGuy/Project_CTR).

```sh
root="$PWD"
checkdir=$(mktemp -d)
ctrtool --intype=cia --romfsdir="$checkdir/files" /tmp/world1-setup-build/World1-Setup-0.1.2.cia
(cd "$checkdir/files" && shasum -a 256 -c "$root/installer/fbi/files.sha256")
```

## Tests

The host test runs the app's SD code in temporary directories. It checks that progress never moves backward, verifies the exact output files and exercises low space, unknown conflicts, an active mod, damaged input, interruption, a simulated power cut and repeat runs. Add `--sanitize` on supported compilers for address and undefined behavior checks.

To test upgrades and rollback, the harness looks for the two original scripts in local Git history. Supply either or both originals directly when history is unavailable.

```sh
python3 -B installer/fbi/test.py "$PARTS" --sanitize \
  --previous-script /path/to/v0.1.0/World1.gm9 \
  --previous-script /path/to/v0.1.1/World1.gm9
```

Check the final CIA in a disposable 3DS profile before publishing. See the [World 1 test record](../../qa/WORLD_ONE.md#installer-verification).
