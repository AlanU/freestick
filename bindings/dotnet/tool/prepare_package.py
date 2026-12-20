#!/usr/bin/env python3
# Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
"""Assembles the native libraries of the NuGet package in runtimes/.

    python3 bindings/dotnet/tool/prepare_package.py --build
        # build the C API library for this computer and add it
    python3 bindings/dotnet/tool/prepare_package.py --from DIR
        # add the libraries other computers built: DIR/<platform>/<library>
    python3 bindings/dotnet/tool/prepare_package.py --check
        # exit 1 unless every platform of a published package is there

Then "dotnet pack bindings/dotnet/src/FreeStick". runtimes/ is ignored by
git. Nothing is published.
"""

import argparse
import os
import platform
import shutil
import subprocess
import sys
from pathlib import Path

PACKAGE = Path(__file__).resolve().parent.parent
ROOT = PACKAGE.parent.parent  # the FreeStick repository
RUNTIMES = PACKAGE / "runtimes"

# The .NET platform names (runtime identifiers) and the library's file name
# there. osx holds a universal library, for both osx-arm64 and osx-x64.
PLATFORMS = {
    "osx": "libfreestick_c.dylib",
    "win-x64": "freestick_c.dll",
    "win-x86": "freestick_c.dll",
    "win-arm64": "freestick_c.dll",
    "linux-x64": "libfreestick_c.so",
    "linux-arm64": "libfreestick_c.so",
}
WINDOWS_ARCHITECTURES = {"win-x64": "x64", "win-x86": "Win32", "win-arm64": "ARM64"}


def fail(message):
    sys.exit(f"prepare_package: {message}")


def host_platform():
    machine = platform.machine().lower()
    arm = machine in ("arm64", "aarch64")
    if sys.platform == "darwin":
        return "osx"
    if sys.platform == "win32":
        return "win-arm64" if arm else "win-x64"
    if sys.platform.startswith("linux") and (arm or machine in ("x86_64", "amd64")):
        return "linux-arm64" if arm else "linux-x64"
    fail(f"no package platform for {sys.platform} on {machine}")


def add(name, library):
    target = RUNTIMES / name / "native" / PLATFORMS[name]
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(library, target)  # follows a symbolic link to the real file
    print(f"prepare_package: {target.relative_to(PACKAGE)}")


def build(name):
    folder = ROOT / "build" / "CMake" / "out" / f"dotnet-{name}"
    options = ["-DCMAKE_BUILD_TYPE=Release", "-DFREESTICK_BUILD_HARNESS=OFF", "-DFREESTICK_BUILD_TESTS=OFF",
               "-DFREESTICK_BUILD_EXAMPLES=OFF"]
    if name == "osx":
        options += ["-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64", "-DCMAKE_OSX_DEPLOYMENT_TARGET=12.0"]
    elif name in WINDOWS_ARCHITECTURES:
        # The C++ runtime is linked in: .NET does not install it.
        options += ["-A", WINDOWS_ARCHITECTURES[name], "-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded"]
    subprocess.run(["cmake", "-S", ROOT / "build" / "CMake", "-B", folder, *options], check=True)
    subprocess.run(["cmake", "--build", folder, "--config", "Release", "--target", "FreeStickCShared",
                    "--parallel", str(os.cpu_count() or 2)], check=True)
    found = [path for path in (folder / "bindings-c").rglob(PLATFORMS[name])]
    if len(found) != 1:
        fail(f"could not find {PLATFORMS[name]} in {folder}")
    return found[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--build", action="store_true", help="build the library for this computer and add it")
    parser.add_argument("--platform", choices=sorted(WINDOWS_ARCHITECTURES),
                        help="with --build on Windows: the architecture to build")
    parser.add_argument("--from", dest="folder", type=Path, help="add the libraries in DIR/<platform>/")
    parser.add_argument("--check", action="store_true", help="exit 1 unless every platform is there")
    args = parser.parse_args()
    if not (args.build or args.folder or args.check):
        parser.error("nothing to do: pass --build, --from DIR or --check")
    if args.build:
        host = host_platform()
        if args.platform and host not in WINDOWS_ARCHITECTURES:
            fail("--platform is for Windows")
        name = args.platform or host
        add(name, build(name))
    if args.folder:
        found = [name for name in PLATFORMS if (args.folder / name / PLATFORMS[name]).is_file()]
        if not found:
            fail(f"no libraries in {args.folder}")
        for name in found:
            add(name, args.folder / name / PLATFORMS[name])
    if args.check:
        missing = [name for name, library in PLATFORMS.items()
                   if not (RUNTIMES / name / "native" / library).is_file()]
        if missing:
            fail("missing from runtimes/: " + ", ".join(missing))
        print("prepare_package: every platform is there")


if __name__ == "__main__":
    main()
