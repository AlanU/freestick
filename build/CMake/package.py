"""Build one release package, locally or in the FreeStick repository's Actions job."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess
import tempfile
import zipfile


PACKAGES = (
    "macos-universal", "windows-x64", "windows-x86", "windows-arm64", "linux-x64", "linux-arm64",
    "ios-arm64", "ios-simulator-universal", "tvos-arm64", "tvos-simulator-universal",
    "apple-xcframework", "android-arm64-v8a", "android-armeabi-v7a", "android-x86",
    "android-x86_64", "web-wasm",
)

# Slices combined into FreeStick.xcframework.
XCFRAMEWORK_SLICES = (
    "macos-universal", "ios-arm64", "ios-simulator-universal", "tvos-arm64",
    "tvos-simulator-universal",
)

WINDOWS_ARCHITECTURES = {"windows-x64": "x64", "windows-x86": "Win32", "windows-arm64": "ARM64"}

APPLE_MOBILE = {
    # package: (CMAKE_SYSTEM_NAME, sysroot, architectures, deployment target)
    "ios-arm64": ("iOS", "iphoneos", "arm64", "15.0"),
    "ios-simulator-universal": ("iOS", "iphonesimulator", "arm64;x86_64", "15.0"),
    "tvos-arm64": ("tvOS", "appletvos", "arm64", "15.0"),
    "tvos-simulator-universal": ("tvOS", "appletvsimulator", "arm64;x86_64", "15.0"),
}


def run(*args, **kwargs):
    subprocess.run([str(arg) for arg in args], check=True, **kwargs)


def host_runs(package):
    """True when this computer can run the package's desktop harness."""
    if package == "windows-arm64":
        return platform.machine().lower() in ("arm64", "aarch64")
    return True


def build_library(package, source, cmake):
    """Configure and build one package; returns (library, CMake options, extra
    files). The extra files include the C API's libraries (c_api_files)."""
    build = source / "out" / ("package-" + package)
    libdir = build / "lib"
    desktop = package.startswith(("macos-", "windows-", "linux-"))
    if package.startswith("linux-"):
        # Built natively: the package must match this computer.
        machine = {"x86_64": "x64", "amd64": "x64", "aarch64": "arm64", "arm64": "arm64"}.get(
            platform.machine().lower())
        if package != "linux-" + str(machine):
            raise RuntimeError(package + " must be built on a " + package[6:] + " Linux computer, not "
                               + platform.machine())
    android = package.startswith("android-")
    web = package == "web-wasm"
    options = [
        "-DCMAKE_BUILD_TYPE=Release",
        "-DFREESTICK_BUILD_HARNESS=" + ("ON" if desktop else "OFF"),
        "-DFREESTICK_BUILD_TESTS=" + ("ON" if desktop else "OFF"),
        "-DFREESTICK_BUILD_EXAMPLES=" + ("ON" if desktop else "OFF"),
        "-DCMAKE_ARCHIVE_OUTPUT_DIRECTORY_RELEASE=" + str(libdir),
        "-DCMAKE_LIBRARY_OUTPUT_DIRECTORY_RELEASE=" + str(libdir),
        "-DCMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE=" + str(build / "bin"),
    ]
    extra = {}
    if package in WINDOWS_ARCHITECTURES:
        options += ["-G", "Visual Studio 17 2022", "-A", WINDOWS_ARCHITECTURES[package],
                    "-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL"]
    elif package == "macos-universal":
        options += ["-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64",
                    "-DCMAKE_OSX_DEPLOYMENT_TARGET=12.0"]
    elif package in APPLE_MOBILE:
        system, sysroot, architectures, target = APPLE_MOBILE[package]
        options += ["-G", "Xcode", "-DCMAKE_SYSTEM_NAME=" + system,
                    "-DCMAKE_OSX_SYSROOT=" + sysroot,
                    "-DCMAKE_OSX_ARCHITECTURES=" + architectures,
                    "-DCMAKE_OSX_DEPLOYMENT_TARGET=" + target]
    elif android:
        ndk = Path(os.environ["ANDROID_NDK_ROOT"]).resolve()
        abi = package.removeprefix("android-")
        options += ["-DCMAKE_TOOLCHAIN_FILE=" + str(ndk / "build/cmake/android.toolchain.cmake"),
                    "-DANDROID_ABI=" + abi, "-DANDROID_PLATFORM=android-28",
                    "-DANDROID_STL=c++_shared", "-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON"]
        triple = {"arm64-v8a": "aarch64-linux-android", "armeabi-v7a": "arm-linux-androideabi",
                  "x86": "i686-linux-android", "x86_64": "x86_64-linux-android"}[abi]
        runtimes = list((ndk / "toolchains/llvm/prebuilt").glob(
            "*/sysroot/usr/lib/" + triple + "/libc++_shared.so"))
        if len(runtimes) != 1:
            raise RuntimeError("Could not uniquely locate Android libc++_shared.so")
        extra["lib/libc++_shared.so"] = runtimes[0]
        extra["ANDROID-NDK-NOTICE.txt"] = ndk / "NOTICE"

    configure = [cmake, "-S", source, "-B", build, *options]
    if web:
        emcmake = shutil.which("emcmake")
        if emcmake is None:
            raise RuntimeError("emcmake not found: activate the emsdk environment first")
        configure.insert(0, emcmake)
    run(*configure)
    build_args = [cmake, "--build", build, "--config", "Release", "--parallel", "4"]
    if web:
        build_args += ["--target", "FreeStick", "FreeStickC", "FreeStickCWeb"]
    if package in APPLE_MOBILE:
        build_args += ["--", "CODE_SIGNING_ALLOWED=NO"]
    run(*build_args)
    if desktop and host_runs(package):
        exe = "CommandLineHarness.exe" if package.startswith("windows-") else "CommandLineHarness"
        run(build / "bin" / exe, "--smoke-test", timeout=30)
        ctest = Path(cmake).with_name("ctest.exe" if package.startswith("windows-") else "ctest")
        run(ctest if ctest.is_file() else "ctest", "--test-dir", build, "-C", "Release",
            "--output-on-failure", timeout=120)

    library = libdir / ("FreeStick.lib" if package.startswith("windows-") else
                        "libFreeStick.so" if android else "libFreeStick.a")
    if not library.is_file():
        raise RuntimeError("Expected library missing: " + str(library))
    extra.update(c_api_files(package, build, libdir))
    return library, options, extra


def c_api_files(package, build, libdir):
    """The C API (bindings/c) files of a package: {destination: built file}."""
    windows = package.startswith("windows-")
    files = {}
    static = "freestick_c_static.lib" if windows else "libfreestick_c_static.a"
    files["lib/" + static] = libdir / static
    if windows:
        # The DLL and its import library.
        files["bin/freestick_c.dll"] = build / "bin" / "freestick_c.dll"
        files["lib/freestick_c.lib"] = libdir / "freestick_c.lib"
    elif package == "web-wasm":
        # The browser module: the C API with FreeStick's browser backends.
        for name in ("freestick_c.js", "freestick_c.wasm"):
            files["web/" + name] = build / "bin" / name
    elif package.startswith("android-"):
        files["lib/libfreestick_c.so"] = libdir / "libfreestick_c.so"
    elif package == "macos-universal":
        files["lib/libfreestick_c.1.dylib"] = libdir / "libfreestick_c.1.dylib"
    elif package.startswith("linux-"):
        files["lib/libfreestick_c.so.1"] = libdir / "libfreestick_c.so.1"
    # iOS and tvOS: the static library only.
    for destination, path in files.items():
        if not path.is_file():
            raise RuntimeError("Expected C API file missing: " + str(path))
    return files


def copy_c_headers(root, destination):
    """The C API header, at bindings/c/include/ as in the repository."""
    target = destination / "bindings/c/include"
    target.mkdir(parents=True, exist_ok=True)
    shutil.copy2(root / "bindings/c/include/freestick_c.h", target / "freestick_c.h")


def copy_headers(root, destination, xcframework=False):
    """Copy the public headers and the EELog headers they include.

    A ZIP keeps the repository layout (inc/ and src/3rdParty/EELog/src/). An
    XCFramework's Headers folder holds the contents of inc/, with EELog at
    src/3rdParty/EELog/src/ inside it, where inc/common/FreeStickLog.h finds it
    by its relative path."""
    for headers in (root / "inc", root / "src/3rdParty/EELog/src"):
        for path in sorted(headers.rglob("*.h")):
            relative = path.relative_to(root)
            if xcframework and headers.name == "inc":
                relative = path.relative_to(headers)
            target = destination / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(path, target)


def make_xcframework(root, source, cmake, stage):
    libraries, c_libraries = {}, {}
    for package in XCFRAMEWORK_SLICES:
        libraries[package], _, extra = build_library(package, source, cmake)
        c_libraries[package] = extra["lib/libfreestick_c_static.a"]
    headers = source / "out" / "package-apple-xcframework" / "Headers"
    shutil.rmtree(headers, ignore_errors=True)
    copy_headers(root, headers, xcframework=True)
    framework = stage / "FreeStick.xcframework"
    arguments = ["xcodebuild", "-create-xcframework"]
    for package in XCFRAMEWORK_SLICES:
        arguments += ["-library", libraries[package], "-headers", headers]
    run(*arguments, "-output", framework)
    # The C API, linked with FreeStick.xcframework.
    c_headers = source / "out" / "package-apple-xcframework" / "CHeaders"
    shutil.rmtree(c_headers, ignore_errors=True)
    c_headers.mkdir(parents=True)
    shutil.copy2(root / "bindings/c/include/freestick_c.h", c_headers / "freestick_c.h")
    arguments = ["xcodebuild", "-create-xcframework"]
    for package in XCFRAMEWORK_SLICES:
        arguments += ["-library", c_libraries[package], "-headers", c_headers]
    run(*arguments, "-output", stage / "FreeStickC.xcframework")
    return [f"-library {package}" for package in XCFRAMEWORK_SLICES]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--package", choices=PACKAGES,
                        default=os.environ.get("FREESTICK_PACKAGE"))
    parser.add_argument("--cmake", default="cmake")
    args = parser.parse_args()
    if args.package is None:
        parser.error("provide --package or FREESTICK_PACKAGE")

    source = Path(__file__).resolve().parent
    root = source.parent.parent
    output = source / "out" / "packages"
    header = (root / "inc/freestick.h").read_text()
    version = ".".join(re.search(r"#define FREESTICK_VERSION_" + part + r"\s+(\d+)", header)[1]
                       for part in ("MAJOR", "MINOR", "PATCH"))
    revision = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=root, text=True).strip()
    name = f"FreeStick-{version}-{args.package}-Release-{revision[:12]}"
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="freestick-package-") as temporary:
        stage = Path(temporary) / name
        stage.mkdir(parents=True)
        if args.package == "apple-xcframework":
            options = make_xcframework(root, source, args.cmake, stage)
        else:
            library, options, extra = build_library(args.package, source, args.cmake)
            (stage / "lib").mkdir()
            shutil.copy2(library, stage / "lib" / library.name)
            copy_headers(root, stage)
            copy_c_headers(root, stage)
            for destination, path in extra.items():
                (stage / destination).parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(path, stage / destination)
            if args.package.startswith("android-"):
                shutil.copytree(root / "src/USB/platform/Android/java", stage / "android/java")
            if args.package == "web-wasm":
                (stage / "web").mkdir(exist_ok=True)
                for glue in ("freestick_webhid.js", "freestick_gamepad.js"):
                    shutil.copy2(root / "src/USB/platform/Web" / glue, stage / "web" / glue)
        shutil.copy2(root / "README.md", stage / "FREESTICK-README.md")
        shutil.copy2(root / "LICENSE", stage / "LICENSE")
        shutil.copy2(source / "PACKAGE-README.md", stage / "README.md")
        metadata = {
            "version": version, "commit": revision, "package": args.package,
            "configuration": "Release", "cmake_options": options,
            "cmake_version": subprocess.check_output([args.cmake, "--version"], text=True),
            "github_run_id": os.environ.get("GITHUB_RUN_ID"),
        }
        (stage / "build-info.json").write_text(json.dumps(metadata, indent=2) + "\n")
        archive = output / (name + ".zip")
        with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as bundle:
            for path in sorted(stage.rglob("*")):
                if path.is_file():
                    bundle.write(path, path.relative_to(stage.parent))
        # Verify the ZIP can be read before advertising it as a release artifact.
        with zipfile.ZipFile(archive) as bundle:
            if bundle.testzip() is not None:
                raise RuntimeError("ZIP integrity check failed")
        digest = hashlib.sha256(archive.read_bytes()).hexdigest()
        archive.with_suffix(".zip.sha256").write_text(f"{digest}  {archive.name}\n")
        print("Created", archive)


if __name__ == "__main__":
    main()
