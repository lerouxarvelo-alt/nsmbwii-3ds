"""Create a World 1 install kit from a checked local overlay and a USA Gold CXI."""
import argparse
import json
from pathlib import Path
import re
from gold import Gold, TITLE, check, digest
import beat

VERSION = "0.1.2"
REPO = "lerouxarvelo-alt/nsmbwii-3ds"
PROJECT = "https://github.com/" + REPO
BASE = PROJECT + "/releases/download/v" + VERSION + "/"
STORE = "https://raw.githubusercontent.com/" + REPO + "/main/3ds/World1.unistore"
PATCH_NAME = "World1-" + VERSION + ".bpm"
SCRIPT = "World1.gm9"
ZIP = "World1-" + VERSION + "-3DS.zip"

ALLOWED = re.compile(r"""
    code\.bin|exheader\.bin|romfs/(?:
      Course/[FW]01-[0-9]{2}\.sarc|Unit/(?:M|S1|S2)_WC[0-9]{2}\.sarc
    | Demo/(?:Opening|Actor/[BGW]1|Avatar/[ML][0-5]|Map/W1|Sheets/(?:Houses|Meadow|SkyGarden)|Tide/R1)\.bin
    | Effect/Common_Ctr\.ptcl
    | Layout/(?:FileSelect|MapSceneTop|NumberSelect|PlaySceneInfoMeter|StockIcon|WiiBoard|WiiLuigi01|WiiMovie|WiiStory|WiiWorld01)\.arc
    | Model/(?:Distant_View/dv_W[A-Za-z0-9_]+\.bc(?:res|tex)|Item/[A-Za-z0-9_]+\.bcres
             |Map_obj/WiiReef(?:Full|Half)\.bcres|Player/(?:Luigi|Mario)\.bcres)
    | Sound/(?:BigRedSound\.bcsar|TwinStory/Opening\.bcstm|Twin/(?:[CA][0-9A-F]{2}|P01)\.bcstm)
    )
""", re.X)


def verify_overlay(root):
    check(not root.is_symlink() and not (root / "build.json").is_symlink(), "Symlinked build")
    manifest = json.loads((root / "build.json").read_text())
    check(manifest["title"] == TITLE and manifest["format"] == 1 and "world-one" in manifest["enabled"]
          and manifest["debug"] is False and manifest["slot"] is None, "Need a World 1 release overlay")
    names = manifest["sha256"]
    check(set(names) == {"code.bin", "exheader.bin"} | {"romfs/" + x for x in manifest["files"]},
          "Build manifest disagrees with asset list")
    check({"romfs/Course/W01-01.sarc", "romfs/Course/W01-24.sarc", "romfs/Layout/WiiWorld01.arc"}
          <= set(names), "Missing World 1 resources")
    check(len(names) == len({name.lower() for name in names}), "FAT path collision")
    files = set()
    for path in root.rglob("*"):
        check(not path.is_symlink(), "Symlink in overlay")
        if not path.is_dir():
            check(path.is_file(), "Invalid entry")
            files.add(path.relative_to(root).as_posix())
    check(files == set(names) | {"build.json"}, "Unlisted or missing asset")
    for path in names:
        check(ALLOWED.fullmatch(path) and len(path) <= 100, "Unexpected path " + path)
        check((root / path).stat().st_size < (64 << 20), "Oversized asset")
    return names


def original(path, gold):
    if path in gold.index or path in ("code.bin", "exheader.bin"):
        return path
    group, name = path.rsplit("/", 1)
    if group == "romfs/Course":
        stage = int(name[4:6])
        candidate = "romfs/Course/1-%d.sarc" % stage
        return candidate if candidate in gold.index else "romfs/Course/1-1.sarc"
    if group == "romfs/Model/Distant_View":
        if name.endswith(".bctex"):
            return group + "/dv_noise.bctex"
        aliases = {"Cave": "Chika", "Deep": "Chika", "Stone": "Toride", "Coral": "Suichu",
                   "Dunes": "Sabaku", "Grove": "Jungle", "SnowTop": "Setsugen", "Beach": "Kaigan",
                   "Cloud": "Sora", "Sky": "Sora", "Keep": "Shiro", "Start_Castle": "Nohara_Castle"}
        return group + "/dv_" + aliases.get(name[4:-6], "Nohara") + ".bcres"
    if group == "romfs/Model/Item":
        return group + "/I_fireflower.bcres"
    if group == "romfs/Model/Map_obj":
        return group + "/obj_water" + name[7:].lower()
    if group == "romfs/Unit":
        unit = {"M": "M_Nohara", "S1": "S1_Kinoko", "S2": "S2_Kinoko_variation"}[name.split("_")[0]]
        return group + "/" + unit + ".sarc"
    if path.endswith(".bcstm"):
        return "romfs/Sound/stream/STRM_BGM_NULL.bcstm"
    if path.startswith(("romfs/Layout/", "romfs/Demo/")):
        return "romfs/Layout/MapSceneTop.arc"
    raise ValueError("No Gold counterpart: " + path)


def validate_kind(name, data):
    """Reject mislabeled files before any resource enters a patch."""
    header = {
        ".sarc": (b"SARC",), ".ptcl": (b"SPBD",), ".arc": (b"darc",),
        ".bcres": (b"CGFX",), ".bctex": (b"CGFX",), ".bcsar": (b"CSAR",), ".bcstm": (b"CSTM",),
        ".bin": (b"AVR2", b"SHT1", b"AFS1", b"GTE1", b"TAC1", b"TWLG", b"WTCM", b"TWLF"),
    }
    if name == "exheader.bin":
        check(len(data) == 2048 and data[:6] == b"BIGRED" and
              data[0x200:0x208][::-1].hex().upper() == TITLE, "Wrong Gold output header")
    elif name == "code.bin":
        check(len(data) >= 1 << 20 and len(data) % 4096 == 0 and data[3] == 0xea,
              "Unexpected patched ARM code")
    else:
        check(data[:4] in header[Path(name).suffix], "Unexpected asset format for " + name)


def make_parts(overlay, gold, directory):
    names = verify_overlay(overlay)
    rows = {}
    encoded_files = []
    for i, name in enumerate(sorted(names), 1):
        origin = original(name, gold)
        src = gold.get(origin)
        data = (overlay / name).read_bytes()
        check(digest(data) == names[name], "Overlay changed: " + name)
        validate_kind(name, data)
        try:
            encoded, copied = beat.bps(src, data, origin == name)
        except ValueError as error:
            raise ValueError(f"{name} from {origin}: {error}") from error
        encoded_files.append((name, encoded))
        rows[name] = {"original": origin, "source": digest(src), "target": names[name],
                      "input": len(src), "output": len(data), "source_copied": copied}
        if i % 50 == 0 or i == len(names):
            print(f"Built {i}/{len(names)}", flush=True)
    # GM9 reopens the patch for every file. On FAT a seek to the end
    # walks the cluster chain. Put small entries first, large streams last.
    encoded_files.sort(key=lambda pair: (len(pair[1]), pair[0]))
    patch = beat.Patch()
    for name, encoded in encoded_files:
        patch.add(name, encoded)
    filename = directory / PATCH_NAME
    patch.write(filename)
    return rows, [filename]

PATCH_DIR = "gm9/in/World1/"
SCRIPT_SD = "gm9/scripts/" + SCRIPT
LUMA = "0:/luma/titles/" + TITLE
CONTENT = "A:/title/00040000/00137E00/content"
HERE = Path(__file__).resolve().parent
LICENSES = ("LICENSE", "SMBNext-LICENSE.txt")


def one_patch(parts):
    check(len(parts) == 1 and parts[0].name == PATCH_NAME, "Expected one World 1 BPM")
    return parts[0]


def us_store(parts):
    patch = PATCH_DIR + one_patch(parts).name
    archive = "sdmc:/" + PATCH_DIR + "World1-" + VERSION + ".uu-tmp.zip"
    # Universal-Updater appends the regex suffix to output. Match just
    # "gm9/" and allow only the exact patch and script in the ZIP. Both
    # are extracted in one pass, with the verified script packaged last.
    permitted = "|".join(name[4:].replace(".", "[.]") for name in (patch, SCRIPT_SD))
    actions = [
        {"type": "downloadFile", "file": BASE + ZIP, "output": archive},
        {"type": "extractFile", "file": archive, "input": "^gm9/(?=(" + permitted + ")$)",
         "output": "sdmc:/gm9/"},
        {"type": "deleteFile", "file": archive},
    ]
    return {
        "storeInfo": {
            "title": "NSMB Wii 3DS - World 1", "author": REPO.split("/")[0],
            "description": "World 1 preview for USA digital NSMB2 Gold Edition",
            "file": "World1.unistore", "url": STORE, "version": 3, "revision": 3
        },
        "storeContent": [{
            "info": {
                "title": "NSMB Wii 3DS - World 1", "author": REPO.split("/")[0],
                "version": "v" + VERSION, "console": ["3DS"], "category": ["game", "utility"],
                "description": "One download. Let it unpack, then hold START at power-on. GodMode9 > HOME > Scripts > World1.",
                "preinstall_message": ("USA digital Gold. 512 MiB free.\n"
                                       "One download. No HOME icon.\n"
                                       "Power off. Hold START at boot.\n"
                                       "GodMode9 > HOME > Scripts > World1"),
                "last_updated": "2026-12-19 at 01:08 (UTC)", "wiki": PROJECT + "#readme",
                # UU treats ANY match as installed. Older releases share
                # the same script path, so identify this version by its BPM.
                "installed_files": ["sdmc:/" + patch]
            },
            "Download World 1": actions
        }]
    }


def free_space(rows, parts):
    # Include FAT padding even for a 64 KiB allocation unit, and SD headroom.
    def allocated(n):
        return ((n + 65535) // 65536) * 65536
    return sum(allocated(r["input"]) + allocated(r["output"]) for r in rows.values()) + sum(
        allocated(p.stat().st_size) for p in parts) + (32 << 20)


def gm9(rows, parts):
    patch = one_patch(parts)
    check(free_space(rows, parts) <= (512 << 20), "Increase SD space requirement")
    script = [
        "# NSMB Wii 3DS World 1 v" + VERSION + " by " + REPO.split("/")[0],
        "# Keep any existing Gold mod active until every new file is verified.",
        'set PREVIEW_MODE "NSMB Wii 3DS - World 1\\nUSA digital Gold Edition\\nOffline install from SD"',
        'set ERRORMSG "Installation stopped. Game and saves are unchanged."',
        'set DEST "' + LUMA + '"',
        'set CONTENT "' + CONTENT + '"',
        'set STAMP "$[DATESTAMP]-$[TIMESTAMP]"',
        'set WORK "0:/gm9/out/World1-$[STAMP]"',
        'set OLD "0:/gm9/out/Gold-backup-$[STAMP]"',
        'set SWAP "no"',
        'set SRC "$[WORK]/input"',
        'set NEW "$[WORK]/overlay"',
        'set PATCH "0:/' + PATCH_DIR + '"',
    ]

    def test(condition, destination):
        script.extend(["if " + condition, "    goto " + destination, "end"])

    script.extend([
        'if exist "$[DEST]"',
        '    if not isdir "$[DEST]"',
        '        goto occupied',
        '    end',
        '    if exist "$[OLD]"',
        '        goto collision',
        '    end',
        '    set SWAP "yes"',
        'end',
    ])
    test('exist "$[WORK]"', "collision")
    test('not isdir "$[CONTENT]"', "unsupported")
    script.extend([
        'set APP "none"',
        'for "$[CONTENT]" *.app',
        '    if imgmount "$[FORPATH]"',
        '        if sha "G:/extheader.bin" ' + rows["exheader.bin"]["source"].upper(),
        '            set APP "$[FORPATH]"',
        '        end',
        '        imgumount',
        '    end',
        'next',
    ])
    test('chk "$[APP]" "none"', "unsupported")
    script.extend([
        'if chk "$[SWAP]" "yes"',
        '    if not ask "Back up the current Gold mod to\\n$[OLD]\\nand install World 1?\\nSaves stay in place. Keep power on."',
        '        goto done',
        '    end',
        'else',
        '    if not ask "Install World 1 on USA Gold?\\nKeep power on until it finishes.\\nLarge files can take time."',
        '        goto done',
        '    end',
        'end',
    ])
    script.append('set PREVIEW_MODE "World 1 - Offline install\\nChecking the package on your SD.\\nKeep the power on."')
    test('not sha "$[PATCH]' + patch.name + '" ' + digest(patch.read_bytes()).upper(), "damaged")
    script.append('set PREVIEW_MODE "World 1 - Offline install\\nPreparing files from Gold.\\nKeep the power on."')
    test('exist "$[WORK]"', "collision")
    script.extend([
        'if not isdir "0:/gm9/out"',
        '    if not mkdir "0:/gm9/out"',
        '        goto space',
        '    end',
        'end',
    ])
    test('not mkdir "$[WORK]"', "space")
    test('not mkdir "$[SRC]"', "badsource")
    test('not mkdir "$[NEW]"', "badsource")
    directory_names = {p.as_posix() for key in rows for p in Path(key).parents if p.as_posix() != "."}
    for subdirectory in sorted(directory_names):
        test(f'not mkdir "$[SRC]/{subdirectory}"', "badsource")
    test('not extrcode "$[APP]" "$[SRC]/code.bin"', "badsource")
    test('not sha "$[SRC]/code.bin" ' + rows["code.bin"]["source"].upper(), "badsource")
    test('not imgmount "$[APP]"', "badsource")
    script.append("# Verify each distinct Gold file. A manual may share the content folder.")
    unique = {}
    for row in rows.values():
        unique[row["original"]] = row["source"]
    unique.pop("code.bin")
    sources = {}
    for i, (key, value) in enumerate(sorted(unique.items())):
        var = "G%d" % i
        sources[key] = "$[" + var + "]"
        gamepath = "extheader.bin" if key == "exheader.bin" else key
        script.append(f'set {var} "G:/{gamepath}"')
        test(f'not sha "$[{var}]" {value.upper()}', "unmount")
    script.append("# GM9's BPM reader requires the same relative paths in both directories.")
    previous = None
    for name, row in sorted(rows.items()):
        if name == "code.bin":
            continue
        parent, _, filename = name.rpartition("/")
        if parent != previous:
            dest = "$[SRC]" + ("/" + parent if parent else "")
            script.append(f'set D "{dest}"')
            previous = parent
        src = sources[row["original"]]
        test(f'not cp "{src}" "$[D]/{filename}"', "unmount")
    script.append("imgumount")
    script.append('set PREVIEW_MODE "World 1 - Offline install\\nApplying one patch from the SD.\\nThe bar can pause on large files.\\nPress A when the patch finishes."')
    test('not applybpm "$[PATCH]' + patch.name + '" "$[SRC]" "$[NEW]"', "badpatch")
    script.append('set PREVIEW_MODE "World 1 - Offline install\\nChecking the installed files.\\nKeep the power on."')
    script.append("# Check every final file before exposing the overlay to Luma.")
    previous = None
    for name, row in sorted(rows.items()):
        parent, _, filename = name.rpartition("/")
        if parent != previous:
            dest = "$[NEW]" + ("/" + parent if parent else "")
            script.append(f'set D "{dest}"')
            previous = parent
        test(f'not sha "$[D]/{filename}" ' + row['target'].upper(), "badpatch")
    script.extend([
        'if not isdir "0:/luma/titles"',
        '    if not mkdir "0:/luma/titles"',
        '        goto conflict',
        '    end',
        'end'
    ])
    script.append('set PREVIEW_MODE "World 1 - Offline install\\nActivating World 1.\\nKeep the power on."')
    # GM9 -n disables cancellation. -k skips a collision and may report
    # success, so check both paths around each same-volume directory rename.
    # The backup is a sibling of WORK. No cleanup can remove the backup.
    script.extend([
        'if chk "$[SWAP]" "yes"',
        '    if not isdir "$[DEST]"',
        '        goto conflict',
        '    end',
        '    if exist "$[OLD]"',
        '        goto conflict',
        '    end',
        '    if not mv -n -k "$[DEST]" "$[OLD]"',
        '        goto parkerror',
        '    end',
        '    if exist "$[DEST]"',
        '        goto recovery',
        '    end',
        '    if not isdir "$[OLD]"',
        '        goto recovery',
        '    end',
        'else',
        '    if exist "$[DEST]"',
        '        goto conflict',
        '    end',
        'end',
    ])
    test('exist "$[DEST]"', "recovery")
    test('not mv -n -k "$[NEW]" "$[DEST]"', "undo")
    test('exist "$[NEW]"', "undo")
    test('not isdir "$[DEST]"', "undo")
    script.extend([
        'rm -o -s "$[WORK]"',
        'set PREVIEW_MODE "World 1 - Installed\\nOpen Gold and select Wii Save."',
        'if chk "$[SWAP]" "yes"',
        '    echo "World 1 installed!\\nPrevious mod saved in\\n$[OLD]\\nOpen Gold and select Wii Save."',
        'else',
        '    echo "World 1 installed!\\nEnable game patching in Luma3DS.\\nOpen Gold and choose Wii Save."',
        'end',
        'goto done',
        '@parkerror',
        'if exist "$[OLD]"',
        '    if exist "$[DEST]"',
        '        goto recovery',
        '    end',
        '    goto undo',
        'end',
        'if not isdir "$[DEST]"',
        '    goto recovery',
        'end',
        'goto conflict',
        '@undo',
        'if exist "$[DEST]"',
        '    goto recovery',
        'end',
        'if not isdir "$[NEW]"',
        '    goto recovery',
        'end',
        'if not chk "$[SWAP]" "yes"',
        '    goto conflict',
        'end',
        'if not isdir "$[OLD]"',
        '    goto recovery',
        'end',
        'if not mv -n -k "$[OLD]" "$[DEST]"',
        '    goto recovery',
        'end',
        'if exist "$[OLD]"',
        '    goto recovery',
        'end',
        'if not isdir "$[DEST]"',
        '    goto recovery',
        'end',
        'echo "Activation failed.\\nYour previous Gold mod was restored.\\nSaves are unchanged."',
        'goto cleanup',
        '@recovery',
        'echo "Check the SD card before retrying.\\nNo cleanup performed. Check\\n$[DEST]\\n$[OLD]\\n$[WORK]"',
        'goto done',
        '@occupied',
        'echo "A file blocks the Gold folder.\\n$[DEST]\\nNo changes made."',
        'goto done',
        '@collision',
        'echo "A staging or backup name is in use.\\nNo changes made. Run again."',
        'goto done',
        '@unsupported',
        'echo "USA digital Gold was not found.\\nCheck your installed game."',
        'goto done',
        '@damaged',
        'echo "Missing or damaged patch.\\nRun Download World 1 or Setup again."',
        'goto done',
        '@space',
        'echo "Could not create a folder.\\nCheck the SD card and free space."',
        'goto done',
        '@unmount',
        'imgumount',
        '@badsource',
        'echo "Could not verify the game files.\\nCheck USA Gold and SD free space."',
        'goto cleanup',
        '@badpatch',
        'echo "Patch or output check failed.\\nNo overlay was installed."',
        'goto cleanup',
        '@conflict',
        'echo "Could not switch mods.\\nCheck SD space and other mods."',
        '@cleanup',
        'rm -o -s "$[WORK]"',
        '@done',
        '# End of installer. Original game material belongs to its respective owners.'
    ])
    for name in LICENSES:
        script.extend(("# " + line).rstrip() for line in (HERE / name).read_text(encoding="ascii").splitlines())
    check(all("\n" not in line and "\r" not in line for line in script), "Unescaped line break")
    check(all(len(line) < 240 for line in script), "Line too long")
    result = ("\n".join(script) + "\n").encode("ascii")
    check(len(result) <= 128 << 10, "Script outside tested size")
    return result


def manual(path, parts, script):
    from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo
    patch = one_patch(parts)
    files = {PATCH_DIR + patch.name: patch}
    files[SCRIPT_SD] = script
    files.update({name: HERE / name for name in (*LICENSES, "INSTALL.txt")})
    with ZipFile(path, "x", allowZip64=False) as zf:
        for name, source in sorted(files.items()):
            info = ZipInfo(name, (2026, 12, 19, 0, 0, 0))
            info.create_system = 3
            info.external_attr = 0o100644 << 16
            zf.writestr(info, source.read_bytes(), compress_type=ZIP_DEFLATED, compresslevel=6)
    check(2 * path.stat().st_size < 512 << 20 and
          path.stat().st_size + patch.stat().st_size + (32 << 20) <= 512 << 20,
          "ZIP exceeds Universal-Updater free space budget")
    with ZipFile(path) as zf:
        check(zf.namelist() == sorted(files), "Bad ZIP file list")
        for name, source in files.items():
            check(zf.read(name) == source.read_bytes(), "Bad ZIP member " + name)


def write_product(out, rows, parts):
    import shutil
    repo = out / "3ds"
    repo.mkdir()
    release = out / "release"
    script = release / SCRIPT
    script.write_bytes(gm9(rows, parts))
    shutil.copyfile(script, repo / SCRIPT)
    for ext in ("svg", "png"):
        qr = "World1-QR." + ext
        shutil.copyfile(HERE.parent / "3ds" / qr, repo / qr)
    shutil.copyfile(repo / "World1-QR.png", release / "World1-QR.png")
    (repo / "World1.unistore").write_text(json.dumps(us_store(parts), indent=2) + "\n")
    manual(release / ZIP, parts, script)
    hashes = {p.name: digest(p.read_bytes()) for p in sorted(release.iterdir())}
    (release / "SHA256SUMS.txt").write_text("".join(h + "  " + name + "\n" for name, h in hashes.items()))


def main():
    from inspect_parts import verify
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", required=True, type=Path, help="Unmodified decrypted USA digital Gold CXI")
    parser.add_argument("--overlay", required=True, type=Path, help="Local World 1 release build including build.json")
    parser.add_argument("--out", required=True, type=Path, help="Fresh output directory outside the build")
    args = parser.parse_args()
    check(not args.out.exists() and args.overlay.resolve() not in args.out.resolve().parents,
          "Use a new directory outside the game and build")
    gold = Gold(args.game)
    verify_overlay(args.overlay)
    release = args.out / "release"
    release.mkdir(parents=True)
    rows, parts = make_parts(args.overlay, gold, release)
    layout = verify(parts, rows, gold, args.overlay)
    print("Independent byte comparisons passed for", len(rows), "files in", len(parts), "patch", flush=True)
    write_product(args.out, rows, parts)
    summary = {
        "files": len(rows), "parts": len(parts), "downloads": 1,
        "download": (release / ZIP).stat().st_size, "patch_bytes": one_patch(parts).stat().st_size,
        "output": sum(r["output"] for r in rows.values()), "source": sum(r["input"] for r in rows.values()),
        "source_copied": sum(r["source_copied"] for r in rows.values()),
        "free_space_estimate": free_space(rows, parts),
        "manifest_sha256": digest((args.overlay / "build.json").read_bytes()),
    }
    (args.out / "report.json").write_text(json.dumps({"summary": summary, "parts": layout, "files": rows},
                                                    indent=2, sort_keys=True) + "\n")
    print(json.dumps(summary, indent=2))


if __name__ == "__main__":
    main()
