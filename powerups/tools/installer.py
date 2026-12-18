#!/usr/bin/env python3
"""Build the player download from a verified local v1.1 overlay and USA Gold originals."""
import argparse
import hashlib
import json
from pathlib import Path
import tempfile
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

import delta
from verify import verify

ROOT = Path(__file__).resolve().parents[1]
GOLD = json.loads((ROOT / "manifests/usa-gold.json").read_text())
VERSION = "1.1.1"
REPO = "lerouxarvelo-alt/nsmb2-wii-powerups"
GITHUB = "https://github.com/" + REPO
DOWNLOAD = GITHUB + "/releases/download/v" + VERSION + "/"
STORE_URL = "https://raw.githubusercontent.com/" + REPO + "/main/3ds/NSMB2.unistore"
PATCH = "NSMB2-Wii-" + VERSION + ".bpm"
SCRIPT = "NSMB2-Wii.gm9"
PATCH_PATH = "gm9/in/NSMB2-Wii/" + PATCH
SCRIPT_PATH = "gm9/scripts/" + SCRIPT
ARCHIVE = "NSMB2-Wii-PowerUps-" + VERSION + "-3DS.zip"
TITLE = "0004000000137E00"
TITLE_DIR = "luma/titles/" + TITLE
GAME_DIR = "A:/title/00040000/00137E00/content"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def require(ok, why):
    if not ok:
        raise ValueError(why)


def files(exefs, romfs, mod):
    """Keep the two new pickup names separate even though they share one input."""
    for name, info in GOLD.items():
        source = romfs / info["original"] if "original" in info else exefs / name
        a = source.read_bytes()
        b = (mod / name).read_bytes()
        require(sha(a) == info["base"], f"Wrong USA Gold input for {name}")
        require(sha(b) == info["patched"], f"Wrong build of {name}")
        yield name, a, b


def store():
    # Fixed SD destinations. The only action on the game is in the reviewed
    # script, which the player launches separately in GodMode9.
    return {
        "storeInfo": {
            "title": "NSMB2 Wii Power-Ups",
            "author": "lerouxarvelo-alt",
            "description": "Wii Power-Ups for NSMB2 digital Gold Edition (USA)",
            "file": "NSMB2.unistore",
            "url": STORE_URL,
            "version": 3,
            "revision": 1,
        },
        "storeContent": [{
            "info": {
                "title": "NSMB2 Wii Power-Ups",
                "author": "lerouxarvelo-alt",
                "version": "v" + VERSION,
                "console": ["3DS"],
                "category": ["game", "utility"],
                "description": "USA digital Gold required. After download, boot GodMode9 with START. Choose HOME > Scripts > NSMB2-Wii.",
                "last_updated": "2026-12-16 at 23:36 (UTC)",
                "wiki": GITHUB + "/blob/main/docs/INSTALL.md",
                "installed_files": ["sdmc:/" + SCRIPT_PATH, "sdmc:/" + PATCH_PATH],
            },
            "Download 3DS patch": [
                {"type": "promptMessage", "message": "USA Gold required. Download patch?\nThen boot with START and use\nGodMode9 > HOME > Scripts\n> NSMB2-Wii."},
                {"type": "mkdir", "directory": "sdmc:/gm9/in/NSMB2-Wii/"},
                {"type": "mkdir", "directory": "sdmc:/gm9/scripts/"},
                {"type": "downloadFile", "file": DOWNLOAD + PATCH, "output": "sdmc:/" + PATCH_PATH},
                {"type": "downloadFile", "file": DOWNLOAD + SCRIPT, "output": "sdmc:/" + SCRIPT_PATH},
            ],
        }],
    }


def script(patch_sha):
    """Emit an auditable script. No writes to installed contents, saves or NAND."""
    require(len(patch_sha) == 64 and bytes.fromhex(patch_sha), "Bad patch digest")
    lines = [
        "# NSMB2 Wii Power-Ups v" + VERSION + " by lerouxarvelo-alt",
        "# Only USA digital Gold. All writes stay on the SD card.",
        "# Run from GodMode9 > HOME > Scripts after the download.",
        'set PREVIEW_MODE "NSMB2 Wii Power-Ups\\nUSA digital Gold Edition\\nSD card install"',
        'set ERRORMSG "Setup stopped. No game or save files were changed."',
        'set PATCH "0:/' + PATCH_PATH + '"',
        'set DEST "0:/' + TITLE_DIR + '"',
        'set CONTENT "' + GAME_DIR + '"',
        'set WORK "0:/gm9/out/NSMB2-$[DATESTAMP]-$[TIMESTAMP]"',
        'set SRC "$[WORK]/input"',
        'set NEW "$[WORK]/overlay"',
        "",
        "# Refuse to merge with an existing overlay, even if it is another version.",
        'if exist "$[DEST]"',
        '    goto existing',
        'end',
        'if not sha "$[PATCH]" ' + patch_sha.upper(),
        '    echo "Missing or damaged patch.\\nDownload again in Universal-Updater."',
        '    goto done',
        'end',
        'if not isdir "$[CONTENT]"',
        '    goto unsupported',
        'end',
        "",
        "# A manual may also be installed. Match the exact game header.",
        'set APP "none"',
        'for "$[CONTENT]" *.app',
        '    if imgmount "$[FORPATH]"',
        '        if sha "G:/extheader.bin" ' + GOLD["exheader.bin"]["base"].upper(),
        '            set APP "$[FORPATH]"',
        '        end',
        '        imgumount',
        '    end',
        'next',
        'if chk "$[APP]" "none"',
        '    goto unsupported',
        'end',
        'if exist "$[WORK]"',
        '    echo "Temporary folder already exists.\\nRun this script again."',
        '    goto done',
        'end',
        'if not ask "Install Wii Power-Ups for USA Gold?\\nKeep 40 MiB free on the SD card.\\nYour save and game stay unchanged."',
        '    goto done',
        'end',
        "",
        "# Work in a new, private directory until every result is verified.",
        'if not mkdir "$[SRC]"',
        '    goto badsource',
        'end',
        'if not mkdir "$[NEW]"',
        '    goto badsource',
        'end',
        'if not extrcode "$[APP]" "$[SRC]/code.bin"',
        '    goto badsource',
        'end',
        'if not imgmount "$[APP]"',
        '    goto badsource',
        'end',
    ]

    for name, entry in GOLD.items():
        if name == "code.bin":
            continue
        original = "romfs/" + entry["original"] if "original" in entry else "extheader.bin"
        lines += [f'if not cp "G:/{original}" "$[SRC]/{name}"',
                  '    imgumount', '    goto badsource', 'end']
    lines += ["imgumount", "", "# Verify every input before invoking the multi-file patcher."]
    for name, entry in GOLD.items():
        lines += [f'if not sha "$[SRC]/{name}" ' + entry["base"].upper(),
                  '    goto badsource', 'end']
    lines += [
        "",
        'if not applybpm "$[PATCH]" "$[SRC]" "$[NEW]"',
        '    goto badpatch',
        'end',
    ]
    for name, entry in GOLD.items():
        lines += [f'if not sha "$[NEW]/{name}" ' + entry["patched"].upper(),
                  '    goto badpatch', 'end']
    lines += [
        "",
        "# The SD-to-SD move is a directory rename. Never merge two mods.",
        'if not isdir "0:/luma/titles"',
        '    if not mkdir "0:/luma/titles"',
        '        goto conflict',
        '    end',
        'end',
        'if exist "$[DEST]"',
        '    goto conflict',
        'end',
        'if not mv -n "$[NEW]" "$[DEST]"',
        '    goto conflict',
        'end',
        'rm -o -s "$[WORK]"',
        'echo "Wii Power-Ups installed!\\nEnable game patching in Luma3DS.\\nRestart and open Gold, Solo Play.\\nLook for Power-Ups in 1-1."',
        'goto done',
        "",
        '@unsupported',
        'echo "USA digital Gold was not found.\\nUse the matching installed game.\\nCartridges are unsupported."',
        'goto done',
        "",
        '@badsource',
        'echo "Could not verify the game files.\\nCheck USA Gold and SD free space.\\nNo overlay was installed."',
        'goto cleanup',
        "",
        '@badpatch',
        'echo "Patch or output check failed.\\nNo overlay was installed."',
        'goto cleanup',
        "",
        '@conflict',
        'echo "Could not activate the new folder.\\nCheck SD space and existing mods."',
        '@cleanup',
        'rm -o -s "$[WORK]"',
        'goto done',
        "",
        "@existing",
    ]
    for name, entry in GOLD.items():
        lines += [f'if not sha "$[DEST]/{name}" ' + entry["patched"].upper(),
                  '    goto occupied', 'end']
    lines += [
        'echo "Wii Power-Ups is already installed.\\nAll 11 files match. No changes made."',
        'goto done',
        "",
        '@occupied',
        'echo "Gold already has a Luma folder.\\nBack it up and move it aside first.\\nNo files replaced."',
        "",
        '@done',
        '# End of installer.',
        '# The two MIT notices below cover the project code and SMBNext headers.',
        '# Nintendo content remains the property of Nintendo.',
    ]
    for path in (ROOT / "LICENSE", ROOT / "docs/SMBNext-LICENSE.txt"):
        lines.append("#")
        lines.extend(("# " + s).rstrip() for s in path.read_text(encoding="ascii").splitlines())
    return ("\n".join(lines) + "\n").encode("ascii")


def write_zip(path, contents):
    with ZipFile(path, "x", compression=ZIP_DEFLATED) as archive:
        for name, data in contents.items():
            item = ZipInfo(name, (2026, 12, 16, 0, 0, 0))
            item.external_attr = 0o100644 << 16
            archive.writestr(item, data, compress_type=ZIP_DEFLATED, compresslevel=9)


def package(exefs, romfs, mod, out):
    require(__debug__, "Use normal Python without -O")
    require(not out.exists() and not out.is_symlink(), "Choose a new output folder")
    verify(mod)
    data = delta.bpm(files(exefs, romfs, mod))
    script_bytes = script(sha(data))
    require(script_bytes == (ROOT / "3ds" / SCRIPT).read_bytes(), "Unexpected patch or script")
    require(store() == json.loads((ROOT / "3ds/NSMB2.unistore").read_text()), "Unexpected store")
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
        stage = Path(tmp) / "release"
        stage.mkdir()
        (stage / PATCH).write_bytes(data)
        (stage / SCRIPT).write_bytes(script_bytes)
        write_zip(stage / ARCHIVE, {
            PATCH_PATH: data, SCRIPT_PATH: script_bytes,
            "INSTALL.txt": (ROOT / "docs/INSTALL.md").read_bytes(),
            "LICENSE": (ROOT / "LICENSE").read_bytes(),
            "SMBNext-LICENSE.txt": (ROOT / "docs/SMBNext-LICENSE.txt").read_bytes(),
        })
        if out.exists() or out.is_symlink():
            raise FileExistsError(out)
        stage.rename(out)
    print(f"Verified player patch {sha(data)}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("exefs", "romfs", "mod", "out"):
        parser.add_argument("--" + arg, type=Path, required=True)
    package(**vars(parser.parse_args()))
