# FreeStick binary release package

Each ZIP contains a Release library in `lib/` (the apple-xcframework ZIP holds
`FreeStick.xcframework` instead), public headers in `inc/`, EELog
headers in `src/3rdParty/EELog/src/`, and build/version information in
`build-info.json`. Keep that directory structure: public headers reference EELog
by relative path. Add `inc/` to your compiler's include paths and include
`freestick.h`. Copyright and license notices are retained in the headers.

These are native libraries; Qt is not required. Link the matching library and
the dependencies below. These packages do not provide a CMake `find_package`
configuration. Use a compatible C++ toolchain and runtime for your application.

| Package | Library and requirements |
| --- | --- |
| macos-universal | Static, arm64 + x86_64, deployment target macOS 12. Link Foundation, GameController, CoreHaptics, CoreFoundation, IOKit and ForceFeedback frameworks. |
| windows-x64, windows-x86, windows-arm64 | Static, MSVC 2022 for x64, 32-bit x86 or ARM64, Release `/MD` runtime. Link xinput, dinput8, dxguid, user32, ole32, oleaut32 and comctl32. Use a compatible Visual C++ redistributable. |
| linux-x64, linux-arm64 | Static, built on Ubuntu 24.04 with GCC/libstdc++; needs Ubuntu 24.04 or later (or another distribution with glibc 2.39 or later), x86-64 or ARM64. The x86-64 build uses only the x86-64 baseline instruction set. Reads controllers through hidraw and evdev; hidraw needs permission for `/dev/hidraw*` (see the Linux part of `build/CMake/README.md` in the FreeStick repository). |
| android-* | Shared, NDK 27.2.12479018, API 28+, named ABI, shared libc++. Package both `.so` files in that ABI's `jniLibs` directory; avoid conflicting copies of libc++ from other dependencies. Include/adapt `android/java` in the Android host app and initialize its existing Activity bridge. This is not an AAR or APK. |
| ios-arm64 | Static, physical iOS devices, deployment target iOS 15. Link Foundation, GameController and CoreHaptics. |
| ios-simulator-universal | Static, arm64 + x86_64 simulator, deployment target iOS 15. Same frameworks as iOS device. Existing FreeStick headers select the NULL backend in the simulator. |
| tvos-arm64 | Static, Apple TV devices, deployment target tvOS 15. Link Foundation, GameController and CoreHaptics. |
| tvos-simulator-universal | Static, arm64 + x86_64 simulator, deployment target tvOS 15. Same frameworks as tvOS device; the NULL backend, as in the iOS simulator. |
| apple-xcframework | `FreeStick.xcframework` with macOS, iOS, iOS simulator, tvOS and tvOS simulator static libraries and their headers. Add it to an Xcode target and link the frameworks listed for each platform above; Xcode adds the headers to the search path. |
| web-wasm | Static WebAssembly library, Emscripten 7.0.5. Link with `em++` and add both browser glue files: `--post-js web/freestick_webhid.js --post-js web/freestick_gamepad.js`. The module must be single-threaded and export `HEAPU8` and `HEAP32` (`-sEXPORTED_RUNTIME_METHODS=HEAPU8,HEAP32`); add `-sALLOW_MEMORY_GROWTH` if memory may grow. Use a compatible Emscripten version. Details: the web section of FREESTICK-README.md and `build/CMake/README.md` in the FreeStick repository. |

## C API

Every package also contains FreeStick's C API (`bindings/c` in the
repository): the header `bindings/c/include/freestick_c.h` and the static
library `freestick_c_static` (`lib/libfreestick_c_static.a`, or
`lib/freestick_c_static.lib` on Windows), which is linked together with the
FreeStick library above; define `FREESTICK_C_STATIC` when you use it. Where the
platform uses shared libraries, the C API also comes as one that contains
FreeStick and exports only the `freestick_*` functions:

| Package | C API shared library |
| --- | --- |
| macos-universal | `lib/libfreestick_c.1.dylib` |
| linux-x64, linux-arm64 | `lib/libfreestick_c.so.1` |
| windows-* | `bin/freestick_c.dll` and its import library `lib/freestick_c.lib` |
| android-* | `lib/libfreestick_c.so` (it uses `libFreeStick.so` and `libc++_shared.so`) |
| web-wasm | `web/freestick_c.js` and `web/freestick_c.wasm`: a browser module that exports the C API, with the browser glue built in |
| apple-xcframework | `FreeStickC.xcframework`: the static C API library for each slice, linked together with `FreeStick.xcframework` |

The iOS and tvOS packages have the static library only.

Device and simulator libraries are separate, not interchangeable; the
apple-xcframework package combines them. Libraries are unsigned; the consuming app handles signing.
Android packages include the NDK notice for the bundled C++ runtime.

The workflow compiles all platforms and runs a desktop initialization smoke test.
That does not validate controller hardware, older OS runtime compatibility, or
mobile app integration. The macOS deployment target permits Monterey, but the
hosted runner uses a newer Xcode SDK; this is not an Xcode 14.2 validation job.
