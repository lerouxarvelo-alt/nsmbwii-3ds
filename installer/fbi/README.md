# World 1 Setup for FBI

[Install on your 3DS](../../README.md#install-on-your-3ds) · [Download the CIA](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.1/World1-Setup-0.1.1.cia) · [Checksums](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v0.1.1/SHA256SUMS.txt)

This HOME Menu utility stages the five World 1 BPM parts and the GodMode9 script. The CIA has its own title ID `000400000E721F00`. The game stays at `0004000000137E00`. Only GodMode9 reads the user's installed Gold files and applies the patches. There is no game image or separate playable title in the installer.

<p><img src="start.png" width="300" alt="Press A on Prepare SD"><img src="ready.png" width="300" alt="All six files verified. Power off and hold START to open GodMode9"></p>

## What the app writes

- Five parts in `sd:/gm9/in/World1/` and `sd:/gm9/scripts/World1.gm9`. No network access is needed after FBI installs the app.
- Setup checks free space and file conflicts. It reuses verified parts and leaves active Gold mods and saves alone. The GodMode9 script asks before backing up an existing Gold mod.
- Setup recognizes the exact v0.1.0 script by length and SHA-256, backs it up to `sd:/gm9/in/World1/World1-0.1.0.gm9.bakNN` and activates the verified replacement. It attempts to restore the script if activation fails. It leaves unknown files untouched.
- Setup copies each new file to an exclusive temporary path, closes it, reads it back and checks the SHA-256 before publishing it. On a fresh card the script appears last. Press **B** during a transfer to pause. Press **A** to resume from previously verified files.
- A power cut can leave a `.tmpNN` file. Setup skips it on the next run. After successful installation you may remove leftover World 1 temporary files, the five BPM parts and the script. Leave other GodMode9 files alone.
- Removing **World 1 Setup** after installation only removes the helper. To disable the mod, follow [the rollback instructions](../INSTALL.txt). Keep both saves.

## Build the CIA

Use a POSIX shell with Python 3.9 or later, a host C compiler, [devkitARM and libctru](https://devkitpro.org/wiki/Getting_Started), [makerom](https://github.com/3DSGuy/Project_CTR/releases/tag/makerom-v0.19.0) and [bannertool](https://github.com/carstene1ns/3ds-bannertool/releases/tag/1.2.3). Set `DEVKITPRO` and `DEVKITARM` to the SDK and toolchain directories. Put the host tools on PATH. Run from the repository root.

Set `PARTS` to a directory containing just the six release inputs listed in [files.sha256](files.sha256). Use the five individual BPM downloads and World1.gm9 from [v0.1.1](https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/tag/v0.1.1), or the matching outputs from the [patch builder](../README.md). The setup app can be rebuilt with these files alone.

```sh
python3 -B installer/fbi/test.py "$PARTS"
python3 -B installer/fbi/build.py "$PARTS" /tmp/world1-setup-build
```

Use a fresh output directory. The builder checks all six digests, generates the HOME Menu art and short chime, compiles the app, and checks the CIA title IDs. The output is `World1-Setup-0.1.1.cia`. No tool downloads or publishes files during this build. The original release used Arm GNU 13.3.1 with the devkitARM 3DS startup objects, linker script, ARM libraries and libctru 2.7.0. A custom compiler wrapper can be selected with `W1_ARM_CC`. Toolchains and packaging metadata can change the CIA digest. Compare the six embedded files as well.

To check the release using [ctrtool](https://github.com/3DSGuy/Project_CTR), extract it to a fresh directory and compare the embedded files with the pinned hashes.

```sh
root="$PWD"
checkdir=$(mktemp -d)
ctrtool --intype=cia --romfsdir="$checkdir/files" /tmp/world1-setup-build/World1-Setup-0.1.1.cia
(cd "$checkdir/files" && shasum -a 256 -c "$root/installer/fbi/files.sha256")
```

## Tests

The host test compiles the same SD file logic as the app and runs it on temporary directories. Add `--sanitize` for address and undefined behavior checks on supported compilers. It exercises a fresh copy, low space, conflicting files, an active mod, damaged input, cancellation, a simulated power cut, resuming and a repeat run. Pass `--previous-script /path/to/v0.1.0/World1.gm9` to include the script upgrade and rollback tests when the previous version is unavailable from Git. Test the final CIA in a disposable 3DS profile before publishing. See [the World 1 test record](../../qa/WORLD_ONE.md#installer-verification).

When publishing another version, update the manifest, script name and file list together. Keep the app ID stable for updates to this project. Choose a separate ID for a fork and update both the RSF and the build check. Generate the FBI QR from the direct public HTTPS URL of the CIA. Keep the UniStore QR pointed at the store.
