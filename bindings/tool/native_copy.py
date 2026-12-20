# Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
"""Copies the FreeStick sources a source package needs into the package.

Used by the packaging scripts of the bindings whose published packages build
FreeStick from source (bindings/flutter/tool, bindings/python/tool). The
repository's own files stay the only copy that is edited: the copies are
ignored by git, and MANIFEST.json records the version, commit and checksums
they came from.
"""

import hashlib
import json
import re
import shutil
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent  # the FreeStick repository
CORE_CMAKE = ROOT / "build" / "CMake" / "CMakeLists.txt"

# What is copied: the same paths in the package's native/ folder.
NATIVE_TREES = ["inc", "src", "bindings/c/include", "bindings/c/src"]
NATIVE_FILES = ["LICENSE", "bindings/c/CMakeLists.txt", "build/CMake/CMakeLists.txt"]
# Not needed to build: other build systems, editor files, notes.
EXCLUDED = re.compile(r"(^|/)(\.[^/]*|build/Qmake(/.*)?|Android\.mk|Application\.mk|README(\.md)?|"
                      r"AndroidManifest\.xml|res(/.*)?)$")


class PackageError(Exception):
    """The package cannot be prepared; the message says why."""


def sha256(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def git(*args):
    try:
        return subprocess.run(["git", "-C", str(ROOT), *args], check=True, capture_output=True,
                              text=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return None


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


def native_versions():
    """(FreeStick version, C API version)."""
    cmake = CORE_CMAKE.read_text()
    core = re.search(r"project\(FreeStick VERSION ([0-9.]+)", cmake)
    c_api = re.search(r"set\(FREESTICK_C_VERSION ([0-9.]+)\)", cmake)
    if not core or not c_api:
        raise PackageError("could not read the FreeStick or C API version")
    return core.group(1), c_api.group(1)


def manifest(files, package_version):
    core, c_api = native_versions()
    commit = git("rev-parse", "HEAD")
    # Uncommitted changes to the copied files make the copy differ from the commit.
    dirty = None
    if commit:
        dirty = bool(git("status", "--porcelain", "--", *NATIVE_TREES, *NATIVE_FILES))
    return {
        "freestick_version": core,
        "c_api_version": c_api,
        "package_version": package_version,
        "commit": commit,
        "uncommitted_changes": dirty,
        "files": {name: sha256(ROOT / name) for name in files},
    }


def copy_native(files, native, package_version):
    """Replaces the folder native with the files and their manifest."""
    if native.exists():
        shutil.rmtree(native)
    for name in files:
        target = native / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(ROOT / name, target)
    (native / "MANIFEST.json").write_text(json.dumps(manifest(files, package_version), indent=2) + "\n")


def native_differences(native):
    """How the folder native differs from the repository; empty when it is current."""
    manifest_path = native / "MANIFEST.json"
    if not manifest_path.exists():
        raise PackageError("native/ has not been prepared: run the packaging script")
    recorded = json.loads(manifest_path.read_text())["files"]
    files = native_sources()
    problems = []
    for name in sorted(set(files) | set(recorded)):
        if name not in recorded:
            problems.append(f"missing from native/: {name}")
        elif name not in files:
            problems.append(f"no longer in the repository: {name}")
        elif not (native / name).is_file():
            problems.append(f"deleted from native/: {name}")
        elif recorded[name] != sha256(ROOT / name) or sha256(native / name) != recorded[name]:
            problems.append(f"changed: {name}")
    return problems
