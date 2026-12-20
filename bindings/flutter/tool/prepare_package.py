#!/usr/bin/env python3
# Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
"""Assembles the FreeStick for Flutter package from the FreeStick repository.

The package builds FreeStick from source on every platform, so the C++ core
and the C API are copied into it; the repository's own files stay the only
copy that is edited. Run this before using the package from the repository,
and before checking or publishing it:

    python3 bindings/flutter/tool/prepare_package.py            # native sources
    python3 bindings/flutter/tool/prepare_package.py --web      # + browser module
    python3 bindings/flutter/tool/prepare_package.py --check    # is it current?
    python3 bindings/flutter/tool/prepare_package.py --web --out DIR
        # a standalone copy of the package in DIR, for validation

It writes (all ignored by git, all included when publishing):

    native/                 inc/, src/, bindings/c/, build/CMake/CMakeLists.txt,
                            LICENSE and MANIFEST.json (version, commit, files)
    darwin/freestick/Sources/freestick/
                            one small file per Apple source, compiled by Swift
                            Package Manager or CocoaPods (neither builds files
                            outside the plugin's darwin/ folder)
    web/                    freestick_c.js and freestick_c.wasm (--web)
    LICENSE                 FreeStick's licence

The browser module is the one prebuilt part: building it needs Emscripten,
which Flutter web builds do not have. --web builds it with Emscripten
(emcmake on PATH, or --emsdk DIR), or copies it from --web-module DIR.
"""

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

PACKAGE = Path(__file__).resolve().parent.parent
ROOT = PACKAGE.parent.parent  # the FreeStick repository
NATIVE = PACKAGE / "native"
CLASSES = PACKAGE / "darwin" / "freestick" / "Sources" / "freestick"
WEB = PACKAGE / "web"
CORE_CMAKE = ROOT / "build" / "CMake" / "CMakeLists.txt"

# What is copied into native/: (source, destination) relative to the roots.
NATIVE_TREES = ["inc", "src", "bindings/c/include", "bindings/c/src"]
NATIVE_FILES = ["LICENSE", "bindings/c/CMakeLists.txt", "build/CMake/CMakeLists.txt"]
# Not needed to build: other build systems, editor files, notes.
EXCLUDED = re.compile(r"(^|/)(\.[^/]*|build/Qmake(/.*)?|Android\.mk|Application\.mk|README(\.md)?|"
                      r"AndroidManifest\.xml|res(/.*)?)$")

WEB_FILES = ["freestick_c.js", "freestick_c.wasm"]


def fail(message):
    print(f"prepare_package: {message}", file=sys.stderr)
    sys.exit(1)


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def native_sources():
    """Relative paths of the files that belong in native/, sorted."""
    files = []
    for tree in NATIVE_TREES:
        for path in sorted((ROOT / tree).rglob("*")):
            relative = path.relative_to(ROOT).as_posix()
            if path.is_file() and not EXCLUDED.search(relative):
                files.append(relative)
    files += NATIVE_FILES
    return sorted(files)


def git(*args):
    try:
        return subprocess.run(["git", "-C", str(ROOT), *args], check=True, capture_output=True,
                              text=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return None


def versions():
    cmake = CORE_CMAKE.read_text()
    core = re.search(r"project\(FreeStick VERSION ([0-9.]+)", cmake)
    c_api = re.search(r"set\(FREESTICK_C_VERSION ([0-9.]+)\)", cmake)
    package = re.search(r"^version: (\S+)", (PACKAGE / "pubspec.yaml").read_text(), re.M)
    if not core or not c_api or not package:
        fail("could not read the FreeStick, C API or package version")
    return core.group(1), c_api.group(1), package.group(1)


def manifest(files):
    core, c_api, package = versions()
    commit = git("rev-parse", "HEAD")
    # Uncommitted changes to the copied files make the copy differ from the commit.
    dirty = None
    if commit:
        dirty = bool(git("status", "--porcelain", "--", *NATIVE_TREES, *NATIVE_FILES))
    return {
        "freestick_version": core,
        "c_api_version": c_api,
        "package_version": package,
        "commit": commit,
        "uncommitted_changes": dirty,
        "files": {name: sha256(ROOT / name) for name in files},
    }


def apple_sources():
    """(common, macOS-only) source paths for the Apple platforms, from the CMake build."""
    cmake = CORE_CMAKE.read_text()
    common, macos = [], []
    for source in re.findall(r'"\$\{FREESTICK_ROOT\}/(src/[^"]+\.(?:cpp|mm|c))"', cmake):
        if "/platform/MacOSX/" in source or "/3rdParty/Mac/" in source:
            macos.append(source)
        elif "/platform/" not in source or "/platform/iOS/" in source or "/platform/NULL/" in source:
            common.append(source)
    if not common or not macos:
        fail("could not find the Apple sources in build/CMake/CMakeLists.txt")
    common.append("bindings/c/src/freestick_c.cpp")
    return common, macos


def generated_classes():
    """The source files write_classes wrote (include/ is part of the repository)."""
    return [path for path in CLASSES.iterdir() if path.is_file()] if CLASSES.exists() else []


def write_classes():
    common, macos = apple_sources()
    CLASSES.mkdir(parents=True, exist_ok=True)
    for generated in generated_classes():
        generated.unlink()
    names = set()
    for source in common + macos:
        name = Path(source).name
        if name in names:
            fail(f"two Apple sources are named {name}")
        names.add(name)
        # native/ is on the include path; the macOS backend does not build for iOS.
        include = f'#include "{source}"\n'
        if source in macos:
            include = f"#include <TargetConditionals.h>\n#if TARGET_OS_OSX\n{include}#endif\n"
        (CLASSES / name).write_text(
            "// Generated by tool/prepare_package.py: compiles a FreeStick source bundled\n"
            "// in native/ (Swift Package Manager and CocoaPods build only this folder).\n"
            + include)


def copy_native(files):
    if NATIVE.exists():
        shutil.rmtree(NATIVE)
    for name in files:
        target = NATIVE / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(ROOT / name, target)
    (NATIVE / "MANIFEST.json").write_text(json.dumps(manifest(files), indent=2) + "\n")
    shutil.copy2(ROOT / "LICENSE", PACKAGE / "LICENSE")


def find_emcmake(emsdk):
    if emsdk:
        env_script = Path(emsdk) / "emsdk_env.sh"
        if not env_script.exists():
            fail(f"{env_script} not found")
        output = subprocess.run(["bash", "-c", f'source "{env_script}" >/dev/null 2>&1 && env -0'],
                                check=True, capture_output=True).stdout
        env = dict(item.split("=", 1) for item in output.decode().split("\0") if "=" in item)
    else:
        env = dict(os.environ)
    if not shutil.which("emcmake", path=env.get("PATH")):
        fail("emcmake not found: activate Emscripten, or pass --emsdk DIR or --web-module DIR")
    return env


def build_web(emsdk):
    env = find_emcmake(emsdk)
    build = ROOT / "build" / "CMake" / "out" / "flutter-web-module"
    cmake = shutil.which("cmake", path=env.get("PATH")) or "cmake"
    subprocess.run(["emcmake", cmake, "-S", str(NATIVE / "build" / "CMake"), "-B", str(build),
                    "-DCMAKE_BUILD_TYPE=Release", "-DFREESTICK_BUILD_TESTS=OFF",
                    "-DFREESTICK_BUILD_EXAMPLES=OFF", "-DFREESTICK_BUILD_HARNESS=OFF",
                    "-DFREESTICK_C_WEB_ENVIRONMENT=web"], check=True, env=env)
    subprocess.run([cmake, "--build", str(build), "--target", "FreeStickCWeb", "--parallel"],
                   check=True, env=env)
    return build / "bindings-c"


def copy_web(module_dir):
    for name in WEB_FILES:
        source = Path(module_dir) / name
        if not source.exists():
            fail(f"{source} not found")
        shutil.copy2(source, WEB / name)


def record_web():
    """Adds the browser module's checksums to the manifest, when it is present."""
    if not all((WEB / name).exists() for name in WEB_FILES):
        return False
    data = json.loads((NATIVE / "MANIFEST.json").read_text())
    data["web_module"] = {name: sha256(WEB / name) for name in WEB_FILES}
    (NATIVE / "MANIFEST.json").write_text(json.dumps(data, indent=2) + "\n")
    return True


def check():
    """Exit 1 when native/ or the Apple source files differ from the repository."""
    problems = []
    manifest_path = NATIVE / "MANIFEST.json"
    if not manifest_path.exists():
        fail("native/ has not been prepared: run tool/prepare_package.py")
    recorded = json.loads(manifest_path.read_text())["files"]
    files = native_sources()
    for name in sorted(set(files) | set(recorded)):
        if name not in recorded:
            problems.append(f"missing from native/: {name}")
        elif name not in files:
            problems.append(f"no longer in the repository: {name}")
        elif recorded[name] != sha256(ROOT / name) or sha256(NATIVE / name) != recorded[name]:
            problems.append(f"changed: {name}")
    common, macos = apple_sources()
    expected = {Path(source).name for source in common + macos}
    present = {path.name for path in generated_classes()}
    if expected != present:
        problems.append(f"{CLASSES.relative_to(PACKAGE)} does not match the Apple sources")
    for problem in problems:
        print(problem)
    if problems:
        fail("the package is out of date: run tool/prepare_package.py")
    print("prepare_package: the package matches the repository")


def copy_package(out):
    out = Path(out).resolve()
    if out.exists() and any(out.iterdir()):
        fail(f"{out} is not empty")
    skip = {".dart_tool", "build", "pubspec.lock", ".flutter-plugins", ".flutter-plugins-dependencies",
            "ephemeral", "Pods", ".gradle", ".cxx", "local.properties"}

    def ignore(directory, names):
        return [name for name in names if name in skip]

    shutil.copytree(PACKAGE, out, ignore=ignore, dirs_exist_ok=True)
    print(f"prepare_package: standalone package in {out}")


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--check", action="store_true", help="only check that the package is current")
    parser.add_argument("--web", action="store_true", help="also build or copy the browser module")
    parser.add_argument("--emsdk", help="the emsdk folder, when emcmake is not on PATH")
    parser.add_argument("--web-module", help="copy freestick_c.js/.wasm from this folder instead of building")
    parser.add_argument("--out", help="also write a standalone copy of the package here")
    args = parser.parse_args()

    if args.check:
        check()
        return
    files = native_sources()
    copy_native(files)
    write_classes()
    print(f"prepare_package: {len(files)} FreeStick files in {NATIVE.relative_to(ROOT)}")
    # pubspec.yaml lists this folder as an asset. Flutter prints an error when
    # it is missing, and Windows builds stop on that.
    WEB.mkdir(exist_ok=True)
    if args.web or args.web_module:
        copy_web(args.web_module or build_web(args.emsdk))
        print(f"prepare_package: browser module in {WEB.relative_to(ROOT)}")
    if not record_web():
        print("prepare_package: no browser module (pass --web to build it)")
    if args.out:
        copy_package(args.out)


if __name__ == "__main__":
    main()
