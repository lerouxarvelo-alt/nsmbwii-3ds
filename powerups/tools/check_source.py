#!/usr/bin/env python3
"""Review the Git index for accidental inclusions before making a public commit."""
import ast
import csv
import json
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
EXTENSIONS = {".cjs", ".cpp", ".csv", ".hpp", ".json", ".md", ".py", ".svg", ".txt", ".yml"}
NAMED_FILES = {"LICENSE", ".gitignore", ".gitattributes", "3ds/NSMB2-Wii.gm9", "3ds/NSMB2.unistore"}
GENERATED = {"FrostAtlas.hpp", "WiiTracks.hpp", "WiiWind.hpp", "WiiMeshes.hpp", "WiiItems.hpp"}
SENSITIVE = re.compile(
    r"(?i)(?:/(?:Users|home)/[^/\s]+/|[a-z]:\\Users\\[^\\]+\\|"
    r"\b192\.168\.\d{1,3}\.\d{1,3}\b|-----BEGIN [A-Z ]*PRIVATE KEY-----|"
    r"gh[pousr]_\w{25,}|github_pat_\w{25,}|https?://[^/\s@]+@|"
    r"data:[\w/+.-]+;base64,[A-Za-z0-9+/=]{80,})"
)


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT)


def check(name, mode):
    path = Path(name)
    if mode not in ("100644", "100755") or name in (".", ".."):
        raise ValueError("unexpected link, index conflict or submodule")
    if path.name in GENERATED or any(p.lower() in {"private", "build", "original", "romfs", "exefs", "node_modules"}
                                     for p in path.parts):
        raise ValueError("private or generated file")
    if name not in NAMED_FILES and path.suffix not in EXTENSIONS:
        raise ValueError("review this file type before including it")
    blob = git("show", ":" + name)
    if len(blob) > 512 * 1024 or b"\x00" in blob:
        raise ValueError("binary or unusually large file")
    text = blob.decode("utf-8")
    if SENSITIVE.search(text):
        raise ValueError("check for a credential, personal path, network address or embedded data")
    if path.suffix == ".py":
        ast.parse(text, filename=name)
    if path.suffix in (".json", ".unistore"):
        json.loads(text)
    if path.suffix == ".svg" and re.search(r"<(?:image|script|foreignObject)\b|href\s*=", text, re.I):
        raise ValueError("unexpected embedded SVG content")
    if path.suffix == ".csv":
        rows = list(csv.reader(text.splitlines()))
        if not rows or any(len(row) != len(rows[0]) for row in rows):
            raise ValueError("inconsistent CSV columns")


def main():
    entries = git("ls-files", "--stage", "-z").decode().strip("\x00").split("\x00")
    if not entries[0]:
        raise SystemExit("The index is empty. Stage the source before checking.")
    failures = []
    for entry in entries:
        info, name = entry.split("\t", 1)
        mode, _, stage = info.split()
        try:
            check(name, mode if stage == "0" else "")
        except (ValueError, SyntaxError) as exc:
            failures.append(f"{name} - {exc}")
    if failures:
        raise SystemExit("\n".join(failures))
    print(f"Checked {len(entries)} tracked source files. Review the staged diff before publishing.")


if __name__ == "__main__":
    main()
