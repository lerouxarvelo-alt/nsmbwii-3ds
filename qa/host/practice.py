"""Make an isolated Azahar checkpoint copy for a practice run.

Usage: python3 -B qa/host/practice.py /path/qap001/playDuel.sav /path/qap002
Both QA profiles must exist, carry an identical profile.json and have paths
of equal byte length. A file copy alone can retain the original SD path.
This helper never starts the game and never writes to the original profile.
"""
import argparse
import json
import os
from pathlib import Path
import struct
import subprocess


def relocate(data, source, target):
    a,b = os.fsencode(source),os.fsencode(target)
    if len(a)!=len(b) or a==b:
        raise ValueError("Use separate QA directories of equal byte length")
    if b in data:
        raise ValueError("Mixed profiles in checkpoint")
    moved=data
    for folder in (b"/Azahar/",b"/azahar/"):
        moved=moved.replace(a+folder,b+folder)
    if a in moved or str(source).encode("utf-16-le") in moved or data==moved:
        raise ValueError("Missing or unrecognized profile path in checkpoint")
    if len(moved)!=len(data) or moved.replace(b,a)!=data:
        raise ValueError("Unexpected change beyond the QA directory names")
    return moved


def copy(checkpoint, target):
    source=checkpoint.resolve(strict=True).parent
    target=target.resolve(strict=True)
    if checkpoint.is_symlink() or checkpoint.suffix!=".sav":
        raise ValueError("Select a real .sav from the QA runner")
    manifests=[]
    for root in (source,target):
        tree=root/"azahar"
        if not tree.is_dir() or tree.is_symlink() or any(p.is_symlink() for p in tree.rglob("*")):
            raise ValueError("Expected an isolated QA profile with no links")
        manifests.append((root/"profile.json").read_bytes())
    if manifests[0]!=manifests[1] or json.loads(manifests[0])["title"]!="0004000000137E00":
        raise ValueError("Use the same verified USA Gold build")
    raw=checkpoint.read_bytes()
    if raw[:3]!=b"CST" or len(raw)<260 or struct.unpack_from("<Q",raw,4)[0]!=0x4000000137E00:
        raise ValueError("Expected a USA Gold snapshot")
    def unpack(packed):
        return subprocess.check_output(["zstd","-qdc"],input=packed)
    original=unpack(raw[256:])
    moved=relocate(original,source,target)
    # Azahar needs the uncompressed stream length in the Zstandard frame.
    z=subprocess.check_output(["zstd","-q","-1","-c","--stream-size="+str(len(moved))],input=moved)
    if unpack(z)!=moved:
        raise ValueError("Snapshot verification failed")
    out=target/checkpoint.name
    with out.open("xb") as f:
        f.write(raw[:256])
        f.write(z)
    return out


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checkpoint",type=Path)
    parser.add_argument("target",type=Path)
    args=parser.parse_args()
    print(copy(args.checkpoint,args.target))
