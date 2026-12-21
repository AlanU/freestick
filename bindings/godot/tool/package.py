#!/usr/bin/env python3
# Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
"""Builds the libraries of the FreeStick addon and packs it as a ZIP file
for the Godot Asset Library or a project's addons/ folder.

    python3 bindings/godot/tool/package.py --build
        # build the libraries (debug and release templates) for this computer
    python3 bindings/godot/tool/package.py --build --platform web
        # for web exports, with Emscripten active (emcmake on PATH)
    python3 bindings/godot/tool/package.py --build --platform ios
        # for iOS devices and the simulator, on a Mac
    python3 bindings/godot/tool/package.py --build --platform android
        # for Android; needs ANDROID_HOME, the NDK (ANDROID_NDK_HOME, or the
        # newest in ANDROID_HOME) and a JDK
    python3 bindings/godot/tool/package.py --from DIR
        # add the libraries other computers built (their bin folders, anywhere
        # below DIR)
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
import urllib.request
import zipfile
from pathlib import Path

PACKAGE = Path(__file__).resolve().parent.parent
ROOT = PACKAGE.parent.parent  # the FreeStick repository
OUT = ROOT / "build" / "CMake" / "out"
ADDON = PACKAGE / "project" / "addons" / "freestick"
BIN = ADDON / "bin"
TARGETS = ("debug", "release")
ANDROID_ABIS = ("arm64-v8a", "armeabi-v7a", "x86_64", "x86")
# Godot's Java classes, to compile the Android plugin; not part of the addon.
GODOT_AAR = "https://repo1.maven.org/maven2/org/godotengine/godot/4.3.0.stable/godot-4.3.0.stable.aar"
# Each target's files below bin/; {} is debug or release. An XCFramework is a folder.
LIBRARIES = {
    "macos": ("libfreestick.macos.template_{}.universal.dylib",),
    "windows": ("libfreestick.windows.template_{}.x86_64.dll", "libfreestick.windows.template_{}.arm64.dll"),
    "linux": ("libfreestick.linux.template_{}.x86_64.so", "libfreestick.linux.template_{}.arm64.so"),
    "web": ("libfreestick.web.template_{}.wasm32.wasm", "libfreestick.web.template_{}.wasm32.nothreads.wasm"),
    "ios": ("libfreestick.ios.template_{}.xcframework",),
    "android": tuple("android/{}/" + abi + "/libfreestick.android.so" for abi in ANDROID_ABIS),
}
ANDROID_PLUGIN = "android/freestick.aar"
TEST_MARK = b"FreeStickTestControllers"


def fail(message):
    sys.exit(f"package: {message}")


def library_names():
    return [name.format(target) for names in LIBRARIES.values() for name in names for target in TARGETS] + [ANDROID_PLUGIN]


def files_of(path):
    """The files of a library: itself, or everything in an XCFramework."""
    return sorted(item for item in path.rglob("*") if item.is_file()) if path.is_dir() else [path]


def is_test_build(path):
    return any(TEST_MARK in item.read_bytes() for item in files_of(path))


def run(*command, **options):
    subprocess.run([str(part) for part in command], check=True, **options)


def cmake(name, target, godot_cpp, *options, command=("cmake",)):
    folder = OUT / f"godot-{name}-template_{target}"
    options = ["-DCMAKE_BUILD_TYPE=Release", f"-DGODOTCPP_TARGET=template_{target}", "-DFREESTICK_GODOT_TESTS=OFF", *options]
    if godot_cpp:
        options.append(f"-DFREESTICK_GODOT_CPP_DIR={godot_cpp}")
    run(*command, "-S", PACKAGE, "-B", folder, *options)
    run("cmake", "--build", folder, "--config", "Release", "--parallel", os.cpu_count() or 2)
    return folder


def build_desktop(godot_cpp):
    arm = platform.machine().lower() in ("arm64", "aarch64")
    architecture = "arm64" if arm else "x86_64"
    for target in TARGETS:
        if sys.platform == "win32":
            cmake(f"windows-{architecture}", target, godot_cpp, "-A", "ARM64" if arm else "x64")
        elif sys.platform == "darwin":
            cmake("macos-universal", target, godot_cpp)
        elif sys.platform.startswith("linux"):
            cmake(f"linux-{architecture}", target, godot_cpp)
        else:
            fail(f"no addon platform for {sys.platform}")


def build_web(godot_cpp):
    if not shutil.which("emcmake"):
        fail("emcmake not found: activate Emscripten first")
    for target in TARGETS:
        for threads in ("ON", "OFF"):
            cmake("web-threads" if threads == "ON" else "web-nothreads", target, godot_cpp,
                  f"-DGODOTCPP_THREADS={threads}", command=(shutil.which("emcmake"), "cmake"))


def build_ios(godot_cpp):
    for target in TARGETS:
        framework = f"libfreestick.ios.template_{target}"
        slices = []
        for sdk, architectures in (("iphoneos", "arm64"), ("iphonesimulator", "arm64;x86_64")):
            sysroot = subprocess.check_output(["xcrun", "--sdk", sdk, "--show-sdk-path"], text=True).strip()
            folder = cmake(f"ios-{sdk}", target, godot_cpp, "-DCMAKE_SYSTEM_NAME=iOS", f"-DCMAKE_OSX_SYSROOT={sysroot}",
                           f"-DCMAKE_OSX_ARCHITECTURES={architectures}")
            slices += ["-framework", folder / "framework" / f"{framework}.framework"]
        output = BIN / f"{framework}.xcframework"
        shutil.rmtree(output, ignore_errors=True)
        run("xcodebuild", "-create-xcframework", *slices, "-output", output)


def newest(folder):
    """The folder in folder with the highest version in its name."""
    folders = [item for item in folder.iterdir() if re.search(r"\d", item.name)] if folder.is_dir() else []
    if not folders:
        fail(f"nothing installed in {folder}")
    return max(folders, key=lambda item: [int(number) for number in re.findall(r"\d+", item.name)])


def build_android(godot_cpp, godot_aar):
    if not os.environ.get("ANDROID_HOME"):
        fail("set ANDROID_HOME to the Android SDK")
    sdk = Path(os.environ["ANDROID_HOME"])
    ndk = Path(os.environ["ANDROID_NDK_HOME"]) if os.environ.get("ANDROID_NDK_HOME") else newest(sdk / "ndk")
    generator = ["-G", "Ninja"] if shutil.which("ninja") else []
    for target in TARGETS:
        for abi in ANDROID_ABIS:
            cmake(f"android-{abi}", target, godot_cpp, *generator, f"-DANDROID_ABI={abi}", "-DANDROID_PLATFORM=android-24",
                  "-DANDROID_STL=c++_static", f"-DCMAKE_TOOLCHAIN_FILE={ndk / 'build' / 'cmake' / 'android.toolchain.cmake'}")
    build_android_plugin(sdk, godot_aar)


def build_android_plugin(sdk, godot_aar):
    """The Android plugin (android/): Java classes and a manifest, as an AAR."""
    work = OUT / "godot-android-plugin"
    shutil.rmtree(work / "classes", ignore_errors=True)
    (work / "classes").mkdir(parents=True)
    if not godot_aar:
        godot_aar = work / GODOT_AAR.rsplit("/", 1)[1]
        if not godot_aar.is_file():
            print(f"package: downloading {GODOT_AAR}")
            partial = godot_aar.with_suffix(".part")
            urllib.request.urlretrieve(GODOT_AAR, partial)
            partial.replace(godot_aar)
    with zipfile.ZipFile(godot_aar) as archive:
        archive.extract("classes.jar", work)
    sources = list((PACKAGE / "android" / "src").rglob("*.java"))
    sources += (ROOT / "src/USB/platform/Android/java/src").rglob("*.java")
    classpath = os.pathsep.join([str(newest(sdk / "platforms") / "android.jar"), str(work / "classes.jar")])
    run("javac", "--release", "11", "-nowarn", "-classpath", classpath, "-d", work / "classes", *sources)
    with zipfile.ZipFile(work / "own.jar", "w", zipfile.ZIP_DEFLATED) as archive:
        for path in files_of(work / "classes"):
            archive.write(path, path.relative_to(work / "classes"))
    output = BIN / ANDROID_PLUGIN
    output.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(output, "w", zipfile.ZIP_DEFLATED) as archive:
        archive.write(PACKAGE / "android" / "AndroidManifest.xml", "AndroidManifest.xml")
        archive.write(work / "own.jar", "classes.jar")
        archive.write(PACKAGE / "android" / "proguard.txt", "proguard.txt")
        archive.writestr("R.txt", "")
    print(f"package: {output.relative_to(PACKAGE)}")


def add_from(folder):
    found = [(path, name) for name in library_names() for path in Path(folder).rglob(name.rsplit("/", 1)[-1])
             if path.as_posix().endswith("/" + name)]
    if not found:
        fail(f"no addon libraries in {folder}")
    for path, name in found:
        if is_test_build(path):
            fail(f"{path} was built with FREESTICK_GODOT_TESTS")
        for item in files_of(path):
            target = BIN / name / item.relative_to(path) if path.is_dir() else BIN / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(item, target)
        print(f"package: bin/{name}")


def check(complete):
    problems = []
    for name in library_names():
        path = BIN / name
        if not path.exists():
            if complete:
                problems.append(f"missing bin/{name}")
        elif is_test_build(path):
            problems.append(f"bin/{name} was built with FREESTICK_GODOT_TESTS: build again with --build")
    for name in ("LICENSE", "LICENSE.godot-cpp.md"):
        if not (ADDON / name).is_file():
            problems.append(f"missing {name} (the CMake build copies it)")
    if not any((BIN / name).exists() for name in library_names()):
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
    files = [ADDON / name for name in ("freestick.gdextension", "plugin.cfg", "export_plugin.gd", "LICENSE", "LICENSE.godot-cpp.md")]
    for name in library_names():
        if (BIN / name).exists():
            files += files_of(BIN / name)
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as archive:
        for path in files:
            archive.write(path, path.relative_to(ADDON.parent.parent))  # addons/freestick/...
        for name in ("README.md", "CHANGELOG.md"):
            archive.write(PACKAGE / name, f"addons/freestick/{name}")
    print(f"package: {target.relative_to(PACKAGE)}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build", action="store_true", help="build the libraries for --platform")
    parser.add_argument("--platform", choices=("desktop", "web", "ios", "android"), default="desktop",
                        help="what --build builds for (default: this computer)")
    parser.add_argument("--godot-aar", help="Godot's Android library, instead of downloading it (--platform android)")
    parser.add_argument("--godot-cpp", help="a copy of godot-cpp, instead of downloading it")
    parser.add_argument("--from", dest="source", metavar="DIR", help="add libraries built elsewhere")
    parser.add_argument("--check", action="store_true", help="require every platform")
    parser.add_argument("--zip", action="store_true", help="write the addon ZIP file")
    arguments = parser.parse_args()
    if not (arguments.build or arguments.source or arguments.check or arguments.zip):
        parser.error("nothing to do")
    if arguments.build:
        if arguments.platform == "android":
            build_android(arguments.godot_cpp, arguments.godot_aar)
        else:
            {"desktop": build_desktop, "web": build_web, "ios": build_ios}[arguments.platform](arguments.godot_cpp)
    if arguments.source:
        add_from(arguments.source)
    problems = check(arguments.check)
    if problems:
        fail("\n  ".join(["the addon is not ready:"] + problems))
    if arguments.zip:
        write_zip()


if __name__ == "__main__":
    main()
