# FreeStick CMake build

## GitHub Actions release packages

The FreeStick repository's `.github/workflows/cmake-packages.yml` builds Release
ZIPs on pull requests, pushes to `master` and manual **Run workflow** requests. Commit the workflow and CMake files to the **FreeStick repository**;
GitHub does not execute workflows of a repository included as a submodule.

The matrix produces universal macOS, iOS and tvOS device and universal simulator
packages, an Apple XCFramework (macOS, iOS and tvOS), Windows x64, x86 and ARM64,
Linux x64, four Android ABIs and a web (Emscripten) package. Each job uploads an
artifact containing a versioned ZIP and SHA-256 checksum. Download it from the
workflow run's **Artifacts** section; the inner ZIP is the release package.
Artifacts expire after 30 days.

To publish a release, raise `FREESTICK_VERSION_*` in `inc/freestick.h` (and the
`project()` version in `build/CMake/CMakeLists.txt`), then on `master` choose
**Actions > FreeStick release packages > Run workflow** and tick **Create a GitHub
release**. After every package builds, the workflow creates release
`v<version>` at that commit with all ZIPs and checksums attached. It refuses a
version that already has a release. Pushes and pull requests never release.

For a release candidate, also enter its number (1, 2, ...): the release is then
`v<version>-rc.<number>`, marked as a pre-release, and the last final release
stays the latest one. The ZIPs carry the final version number and their commit.

The Windows ARM64 package is cross-compiled on an x64 runner, so its harness
smoke test is skipped.

Package contents and link requirements are described in [PACKAGE-README.md](PACKAGE-README.md).
The helper can also be run from any directory on the matching platform:

```sh
python3 build/CMake/package.py --package macos-universal
```

The example above assumes your working directory is the FreeStick root. Use
`--cmake /path/to/cmake` if needed. Android builds require `ANDROID_NDK_ROOT` to
point to NDK 27.2.12479018; Actions installs it automatically. Generated builds
and packages stay inside the already-ignored `build/CMake/out/` directory.

Hosted runner images follow [GitHub's runner image list](https://github.com/actions/runner-images).
Apple jobs use the runner's default Xcode; they do not test the older Xcode 14.2
toolchain. Their deployment targets are macOS 12, iOS 15 and tvOS 15. The web job
uses Emscripten 7.0.5.

This entry point lives beside `build/QT`; sources stay in their original locations.
FreeStick and CommandLineHarness do not depend on Qt. Requires CMake 3.21+ and a
C++11 compiler, plus the platform SDK. Existing qmake projects remain available.

Run these commands from the FreeStick repository root. Keep generated files in
`build/CMake/out/<platform>-<configuration>` (ignored by Git), or another separate
binary directory. Never use the same binary directory for different toolchains.

## Desktop (macOS, Windows, Linux)

```sh
cmake -S build/CMake -B build/CMake/out/desktop-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/CMake/out/desktop-debug --config Debug --parallel
```

On macOS/Linux with Makefiles or Ninja, run:

```sh
build/CMake/out/desktop-debug/CommandLineHarness --smoke-test
build/CMake/out/desktop-debug/CommandLineHarness
```

With Visual Studio, the executable is normally
`build/CMake/out/desktop-debug/Debug/CommandLineHarness.exe`.
Use a Visual Studio developer shell on Windows. For Release, use a separate
binary directory and `-DCMAKE_BUILD_TYPE=Release`; for Visual Studio or Xcode,
select `--config Release` instead.

The harness writes startup and controller event messages directly to `std::cout`,
independently of FreeStick's logging. The library keeps its default disabled
EELog configuration; the harness does not enable library diagnostics. This also
applies to Release builds and the existing qmake harness project.

The C API (`bindings/c`, option `FREESTICK_BUILD_C_API`, on by default) adds
the targets `FreeStick::C` (static), `FreeStick::CShared` (shared) and, with
Emscripten, `FreeStickCWeb` (the browser module `freestick_c.js` and
`freestick_c.wasm`). See [bindings/c/README.md](../../bindings/c/README.md).

`FREESTICK_COMMUNITY_MAPPINGS=OFF` leaves out the bundled community list of
controller mappings (about 28 KB; see
[the README](../../README.md#controllers-without-a-built-in-mapping)).
`FREESTICK_BUILD_TOOLS=ON` builds the tool that updates it
([tools/community-mappings](../../tools/community-mappings)).

Desktop builds also build the controller-free tests (`FREESTICK_BUILD_TESTS`)
and the examples (`FREESTICK_BUILD_EXAMPLES`), both on by default when this
directory is the top-level project and off for Android, iOS, tvOS and the web.
Run the tests with CTest:

```sh
ctest --test-dir build/CMake/out/desktop-debug -C Debug --output-on-failure
```

`ExtensionExample [seconds]` runs the platform's device manager with the
example extension in `examples/extension`, printing each controller that
connects.

The smoke test initializes the platform manager, updates once, and exits without
opening the Mac HUD. It checks startup/linkage, not physical controller behavior.
The normal Mac harness runs an AppKit event loop; use its Quit menu to exit.
On Windows/Linux, enter `q` then Return to exit (EOF also exits).

**Linux reads HID game controllers through hidraw** (`/dev/hidrawN`):
the report descriptor from sysfs, parsed by FreeStick, and input reports read
without blocking in `update()`, so call `update()` regularly. Only devices whose
top-level collection is a Joystick, Gamepad or Multi-axis Controller are opened.
hidraw nodes belong to root by default; install the distribution's
`steam-devices` package, which covers common controllers, or give the logged-in
user access with a udev rule per controller, then replug it:

```
# /etc/udev/rules.d/70-freestick.rules
KERNEL=="hidraw*", ATTRS{idVendor}=="046d", ATTRS{idProduct}=="c216", MODE="0660", TAG+="uaccess"
```

A controller that cannot be opened is logged (with `TURN_ON_LOGGING`) and
counted by `FSLinuxHIDJoystickDeviceManager::deniedCount()`.

**Every other joystick is read through evdev** (`/dev/input/eventN`): controllers
without a HID interface, such as wired Xbox controllers (xpad), and HID
controllers whose hidraw node the user cannot open. systemd gives the logged-in
user access to joystick evdev nodes, so these need no udev rule. Evdev values are
the kernel driver's; element IDs are `0x10000 | key code` and `0x30000 | abs
code`, not HID usages. A HID controller read through evdev is marked
(`FSLinuxEvdevJoystick::isLimitedHIDView()`); once its hidraw node can be opened,
hidraw takes it over. Rumble uses evdev force feedback (FF_RUMBLE) for both.

For a universal macOS library/executable, add
`-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` when configuring a fresh binary directory.
Set `CMAKE_OSX_DEPLOYMENT_TARGET` explicitly if you require an older Apple OS.

If CMake is not on PATH, Qt's installation may provide it; on this development
Mac it is `/Users/alan/Qt/Tools/CMake/CMake.app/Contents/bin/cmake`.
Qt Creator can open this directory's `CMakeLists.txt` with a desktop kit.

## Android native library

```sh
cmake -S build/CMake -B build/CMake/out/android-arm64 \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_ROOT/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-28 \
  -DCMAKE_BUILD_TYPE=Debug
cmake --build build/CMake/out/android-arm64 --parallel
```

This produces `libFreeStick.so`. The NDK supplies JNI headers; a host JDK include
path is not needed to compile the native library. The consuming Android app must
still package the existing Java bridge in `src/USB/platform/Android/java` and
initialize it through its Activity. This build does not create an APK or validate
Java integration. Choose API level and ABI to match the consuming application.

## iOS library

```sh
cmake -S build/CMake -B build/CMake/out/ios -G Xcode \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos \
  -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build build/CMake/out/ios --config Debug --target FreeStick -- \
  CODE_SIGNING_ALLOWED=NO
```

For a simulator library, configure a separate directory with
`-DCMAKE_OSX_SYSROOT=iphonesimulator` and the desired simulator architecture.
For tvOS, use `-DCMAKE_SYSTEM_NAME=tvOS` with `-DCMAKE_OSX_SYSROOT=appletvos` or
`appletvsimulator`.
FreeStick's public header currently selects the NULL backend for iOS simulators.
The desktop command-line harness is disabled for iOS and Android; physical input
on those platforms requires a host app and device testing.

## Web library

The web backend reads game controllers two ways:

* WebHID (Chrome and Edge on desktop computers): the controller's HID reports,
  with the same mappings as macOS.
* The Gamepad API (most browsers, including Safari and Firefox): the values the
  browser reports, already processed, without HID usages. A controller appears
  after one of its buttons is pressed while the page is visible.

`FSWebJoystickDeviceManager` holds both; a controller that WebHID has open is
not listed again through the Gamepad API (see
`FSWebGamepadJoystickDeviceManager::reconcile`). Build it with [Emscripten](https://emscripten.org)
after activating the emsdk environment (`source <emsdk>/emsdk_env.sh`):

```sh
emcmake cmake -S build/CMake -B build/CMake/out/web -DCMAKE_BUILD_TYPE=Release
cmake --build build/CMake/out/web --target FreeStick
```

The harness is not built for the web. FreeStick adds its browser glue
(`src/USB/platform/Web/freestick_webhid.js` and `freestick_gamepad.js`) to the
module that links it with `--post-js`, so that module needs:

* a single thread (no pthreads). WebHID input arrives as browser events; the
  Gamepad API has none, so call the device manager's `update()` regularly (for
  example once per frame) to poll it;
* the runtime values `HEAPU8` and `HEAP32` exported
  (`-sEXPORTED_RUNTIME_METHODS=HEAPU8,HEAP32`) and `-sALLOW_MEMORY_GROWTH`
  if memory may grow;
* `-fwasm-exceptions` on every compiled source if the module uses C++ exceptions.

The glue is `Module.freestickWebHID`. After the device manager's `init()`, call
its `start()` to open the controllers the user allowed before and to follow
connects and disconnects. Call its `requestDevice()` from a button press to
show the browser's chooser; browsers refuse it otherwise. Pages must be served over HTTPS
or from `localhost`. `vibrate()` uses the browser's Gamepad API
(`vibrationActuator`), which works only for controllers the browser can drive,
and only after one of the controller's buttons has been pressed. Element IDs are `(usage page << 16) | usage`, the same as
the macOS IOKit HID backend, so existing HID controller mappings apply.

The Gamepad API glue is `Module.freestickGamepad`; `update()` polls it. Its
element IDs are `0x100 + i` for button *i* and `0x200 + i` for axis *i* when the
browser uses its standard layout (mapped to FreeStick inputs), and `0x1100 + i`
and `0x1200 + i` otherwise (left unmapped). Vendor and product IDs are known only
when the browser's gamepad ID string names them.

Toolchain configuration follows the [CMake toolchains documentation](https://cmake.org/cmake/help/latest/manual/cmake-toolchains.7.html).

## Integration with the future application CMake build

```cmake
add_subdirectory("${PROJECT_SOURCE_DIR}/3rdParty/freestick/build/CMake"
                 "${CMAKE_CURRENT_BINARY_DIR}/freestick")
target_link_libraries(MyApplication PRIVATE FreeStick::FreeStick)
```

The target carries its public include directory, C++ requirement and platform
link dependencies. The harness defaults to ON for standalone desktop builds and
OFF when included by another project; override with `FREESTICK_BUILD_HARNESS`.
FreeStick remains static on desktop/iOS and shared on Android, matching qmake.
Apple library Objective-C++ sources use ARC; the existing Mac harness retains its
manual memory management. No application migration or installation/export package
is included in this first phase.

## Migration validation

Verified on the development Mac:

- macOS Debug: library and harness build; `--smoke-test` exits successfully.
- macOS Release: universal arm64/x86_64 library and harness build; smoke test exits
  successfully on the host architecture.
- Android: ARM64 shared library builds with NDK 27.2.12479018, API 28.
- iOS: ARM64 Debug static library builds with Xcode and the iOS 26.5 SDK,
  with signing disabled.

Windows and Linux builds still need native validation. Mobile device runtime,
iOS simulator, older OS deployment targets, and actual controller events have
not been validated. Existing compiler warnings remain.
