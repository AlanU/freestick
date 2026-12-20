#!/usr/bin/env python3
# Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
"""Assembles what a source distribution of the Python package needs.

Wheels are built from the repository directly. A source distribution has to
hold FreeStick's own sources, so run this before making one:

    python3 bindings/python/tool/prepare_package.py          # write native/ and LICENSE
    python3 bindings/python/tool/prepare_package.py --check  # are they current?

LICENSE is needed for wheels too. Both are ignored by git. Nothing is
published.
"""

import argparse
import shutil
import sys
import tomllib
from pathlib import Path

PACKAGE = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(PACKAGE.parent / "tool"))
import native_copy

NATIVE = PACKAGE / "native"


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--check", action="store_true", help="only check that native/ is current")
    args = parser.parse_args()
    if args.check:
        problems = native_copy.native_differences(NATIVE)
        if problems:
            print(*problems, sep="\n")
            raise native_copy.PackageError("native/ is out of date: run tool/prepare_package.py")
        print("prepare_package: native/ matches the repository")
        return
    version = tomllib.loads((PACKAGE / "pyproject.toml").read_text())["project"]["version"]
    files = native_copy.native_sources()
    native_copy.copy_native(files, NATIVE, version)
    shutil.copy2(native_copy.ROOT / "LICENSE", PACKAGE / "LICENSE")
    print(f"prepare_package: {len(files)} FreeStick files in {NATIVE.relative_to(native_copy.ROOT)}")


if __name__ == "__main__":
    try:
        main()
    except native_copy.PackageError as error:
        sys.exit(f"prepare_package: {error}")
