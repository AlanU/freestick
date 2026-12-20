#!/usr/bin/env python3
# Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
"""Builds the libraries of the FreeStick addon and packs it as a ZIP file
for the Godot Asset Library or a project's addons/ folder.

    python3 bindings/godot/tool/package.py --build
        # build both libraries (debug and release templates) for this computer
    python3 bindings/godot/tool/package.py --from DIR
        # add the libraries other computers built (any folder layout below DIR)
    python3 bindings/godot/tool/package.py --check
        # exit 1 unless every platform of a published addon is there
    python3 bindings/godot/tool/package.py --zip
        # write dist/freestick-godot-<version>.zip

The libraries go to project/addons/freestick/bin, which git ignores. A
library built with FREESTICK_GODOT_TESTS is refused. Nothing is published.
"""

import argparse
import os
import platform
import re
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

PACKAGE = Path(__file__).resolve().parent.parent
ROOT = PACKAGE.parent.parent  # the FreeStick repository
ADDON = PACKAGE / "project" / "addons" / "freestick"
BIN = ADDON / "bin"
TARGETS = ("template_debug", "template_release")
# Platform and architecture as Godot names them, with the library suffix.
PLATFORMS = {
    ("macos", "universal"): "dylib",
    ("windows", "x86_64"): "dll",
    ("windows", "arm64"): "dll",
    ("linux", "x86_64"): "so",
    ("linux", "arm64"): "so",
}
TEST_MARK = b"FreeStickTestControllers"


def fail(message):
    sys.exit(f"package: {message}")


def library_names():
    return [f"libfreestick.{system}.{target}.{architecture}.{suffix}"
            for (system, architecture), suffix in PLATFORMS.items() for target in TARGETS]


def host_platform():
    machine = platform.machine().lower()
    arm = machine in ("arm64", "aarch64")
    if sys.platform == "darwin":
        return "macos", "universal"
    if sys.platform == "win32":
        return "windows", "arm64" if arm else "x86_64"
    if sys.platform.startswith("linux") and (arm or machine in ("x86_64", "amd64")):
        return "linux", "arm64" if arm else "x86_64"
    fail(f"no addon platform for {sys.platform} on {machine}")


def is_test_build(path):
    return TEST_MARK in path.read_bytes()


def build(godot_cpp):
    system, architecture = host_platform()
    for target in TARGETS:
        folder = ROOT / "build" / "CMake" / "out" / f"godot-{system}-{architecture}-{target}"
        options = ["-DCMAKE_BUILD_TYPE=Release", f"-DGODOTCPP_TARGET={target}", "-DFREESTICK_GODOT_TESTS=OFF"]
        if godot_cpp:
            options.append(f"-DFREESTICK_GODOT_CPP_DIR={godot_cpp}")
        if system == "windows":
            options += ["-A", "ARM64" if architecture == "arm64" else "x64"]
        subprocess.run(["cmake", "-S", PACKAGE, "-B", folder, *options], check=True)
        subprocess.run(["cmake", "--build", folder, "--config", "Release", "--parallel", str(os.cpu_count() or 2)],
                       check=True)


def add_from(folder):
    names = set(library_names())
    found = [path for path in Path(folder).rglob("libfreestick.*") if path.name in names]
    if not found:
        fail(f"no addon libraries in {folder}")
    BIN.mkdir(parents=True, exist_ok=True)
    for path in found:
        if is_test_build(path):
            fail(f"{path} was built with FREESTICK_GODOT_TESTS")
        shutil.copy2(path, BIN / path.name)
        print(f"package: {(BIN / path.name).relative_to(PACKAGE)}")


def check(complete):
    problems = []
    for name in library_names():
        path = BIN / name
        if not path.is_file():
            if complete:
                problems.append(f"missing bin/{name}")
        elif is_test_build(path):
            problems.append(f"bin/{name} was built with FREESTICK_GODOT_TESTS: build again with --build")
    for name in ("LICENSE", "LICENSE.godot-cpp.md"):
        if not (ADDON / name).is_file():
            problems.append(f"missing {name} (the CMake build copies it)")
    if not any((BIN / name).is_file() for name in library_names()):
        problems.append("no libraries: run with --build or --from")
    return problems


def version():
    match = re.search(r"^## (\d+\.\d+\.\d+\S*)", (PACKAGE / "CHANGELOG.md").read_text(encoding="utf-8"), re.M)
    if not match:
        fail("CHANGELOG.md has no version heading")
    return match[1]


def write_zip():
    target = PACKAGE / "dist" / f"freestick-godot-{version()}.zip"
    target.parent.mkdir(exist_ok=True)
    files = [ADDON / "freestick.gdextension", ADDON / "LICENSE", ADDON / "LICENSE.godot-cpp.md"]
    files += sorted(BIN / name for name in library_names() if (BIN / name).is_file())
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as archive:
        for path in files:
            archive.write(path, path.relative_to(ADDON.parent.parent))  # addons/freestick/...
        for name in ("README.md", "CHANGELOG.md"):
            archive.write(PACKAGE / name, f"addons/freestick/{name}")
    print(f"package: {target.relative_to(PACKAGE)}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build", action="store_true", help="build the libraries for this computer")
    parser.add_argument("--godot-cpp", help="a copy of godot-cpp, instead of downloading it")
    parser.add_argument("--from", dest="source", metavar="DIR", help="add libraries built elsewhere")
    parser.add_argument("--check", action="store_true", help="require every platform")
    parser.add_argument("--zip", action="store_true", help="write the addon ZIP file")
    arguments = parser.parse_args()
    if not (arguments.build or arguments.source or arguments.check or arguments.zip):
        parser.error("nothing to do")
    if arguments.build:
        build(arguments.godot_cpp)
    if arguments.source:
        add_from(arguments.source)
    problems = check(arguments.check)
    if problems:
        fail("\n  ".join(["the addon is not ready:"] + problems))
    if arguments.zip:
        write_zip()


if __name__ == "__main__":
    main()
