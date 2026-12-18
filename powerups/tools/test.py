#!/usr/bin/env python3
"""Compile and run the standalone mechanics tests without any Nintendo files."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sanitize", action="store_true", help="Enable AddressSanitizer and UBSan")
    parser.add_argument("--headers", type=Path, metavar="CHECKOUT",
                        help="Also check pose and sound transitions using nsmb2-headers")
    args = parser.parse_args()
    compiler = shutil.which(os.getenv("CXX", "c++"))
    if not compiler:
        parser.error("Set CXX to a C++17 compiler, such as clang++ or g++.")
    options = ["-std=c++17", "-O1", "-g", "-Wall", "-Wextra", "-UNDEBUG"]
    suites = ["Mechanics", "Suits"]
    if args.sanitize:
        options += ["-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                    "-fno-omit-frame-pointer"]
    if args.headers:
        include = args.headers.resolve() / "include"
        if not (include / "sound/SoundId.h").is_file():
            parser.error("--headers must point to the root of the nsmb2-headers checkout.")
        options += ["-isystem", str(include)]
        suites.append("Transitions")
    count = 0
    with tempfile.TemporaryDirectory(prefix="powerups-tests-") as tmp:
        for suite in suites:
            print(f"\n{suite}", flush=True)
            exe = Path(tmp) / suite
            source = ROOT / "tests" / (suite + ".cpp")
            subprocess.run([compiler, *options, source, "-o", exe], check=True)
            result = subprocess.run([exe], stdout=subprocess.PIPE, text=True)
            print(result.stdout, end="")
            result.check_returncode()
            passed = sum(line.startswith("PASS") for line in result.stdout.splitlines())
            if not passed:
                raise SystemExit(f"No checks reported in {suite}")
            count += passed
    print(f"\n{count} checks passed in {len(suites)} suites.")


if __name__ == "__main__":
    main()
