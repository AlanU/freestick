# FreeStick

**A cross-platform game controller and joystick library for C++11.**

FreeStick finds game controllers, follows them as they connect and disconnect, and reports their buttons, sticks, triggers and D-pads as named inputs (A, B, left stick X, D-pad up and so on) through one listener interface on every platform. Underneath, it uses each platform's own controller API, and for HID controllers it translates raw HID elements into named inputs with built-in mappings that you can extend or replace at runtime.

FreeStick has no dependencies beyond the platform SDK and is licensed under the [zlib license](#license).

> **Status:** alpha. The API may still change. The web backend is experimental.

## Features

- **One API everywhere:** the same listener callbacks and input names on desktop, mobile and the web.
- **Connect and disconnect events**, with an ID for each controller.
- **Named inputs** (`FSDeviceInput`): face buttons, shoulders, triggers, sticks, stick buttons, D-pad, Start, Select and Home, with normalized values.
- **Built-in mappings** for popular controllers, which can be added to or replaced at runtime on the HID backends.
- **Automatic dead zones:** each axis learns its resting range when the controller connects.
- **Raw access for diagnostics:** element IDs, logical ranges and raw values, including for controls a mapping does not name.
- **Rumble** where the platform and controller support it.
- **Small and portable:** C++11, built with CMake, no third-party libraries.

## Supported platforms

| Platform | Controller APIs | Status |
|---|---|---|
| macOS | IOHID (HID controllers), GameController (MFi controllers) | Alpha |
| iOS, tvOS | GameController (MFi controllers) | Alpha; the iOS Simulator uses the NULL backend |
| Android, Fire TV | Android input devices, through a Java/JNI bridge | Alpha |
| Windows | XInput and DirectInput | Alpha |
| Web (WebAssembly) | WebHID and the Gamepad API, built with Emscripten | Experimental |
| Linux | None yet: builds with the NULL backend | Builds |

On any other platform FreeStick builds with a NULL backend, so code that uses it still compiles and runs, without controllers.

## Quick start

Implement `IFSJoystickListener`, register it with the device manager, and call `update()` regularly (for example once per frame):

```c++
#include "freestick.h"
#include <iostream>

using namespace freestick;

class ControllerListener : public IFSJoystickListener
{
public:
    void onConnect(FSBaseEvent event) override
    {
        std::cout << "Controller " << event.getDeviceID() << " connected\n";
    }
    void onDisconnect(FSBaseEvent event) override
    {
        std::cout << "Controller " << event.getDeviceID() << " disconnected\n";
    }
    void onButtonDown(FSDeviceInputEvent event) override
    {
        if (event.getInputType() == ButtonA)
            std::cout << "A pressed\n";
    }
    void onButtonUp(FSDeviceInputEvent event) override {}
    void onStickMove(FSDeviceInputEvent event) override
    {
        if (event.getInputType() == XAxis)
            std::cout << "Left stick X: " << event.getNewInputValue() << "\n";
    }
};

int main()
{
    ControllerListener listener;
    FreeStickDeviceManager manager; // the backend for this platform
    manager.init();
    manager.ListenForAllJoysticksForEventTypes(
        FS_JOYSTICK_CONNECTED_EVENT | FS_JOYSTICK_DISCONNECT_EVENT |
        FS_BUTTON_EVENT | FS_AXIS_EVENT | FS_TRIGGER_EVENT,
        listener);

    for (;;) // your application's main loop
    {
        manager.update();
        // ...
    }
}
```

`FreeStickDeviceManager` is chosen by `freestick.h` for the platform you build for. On macOS, HID events arrive through the run loop of the thread that called `init()`, so that run loop must be running (an AppKit application's main thread already does this).

## Building

Requirements:

- [CMake](https://cmake.org) 3.21 or newer
- A C++11 compiler and the SDK for the target platform
- For the web: [Emscripten](https://emscripten.org)

Build the library and the command-line test harness from the repository root:

```sh
cmake -S build/CMake -B build/CMake/out/desktop-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/CMake/out/desktop-debug --config Debug --parallel
build/CMake/out/desktop-debug/CommandLineHarness
```

The harness prints controller events as they happen; `--smoke-test` only checks that the library starts. On Windows, use a Visual Studio developer shell; the harness is then in `build/CMake/out/desktop-debug/Debug/`.

| Target | How to build |
|---|---|
| macOS, Windows, Linux | The commands above. Add `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` for a universal macOS build. |
| iOS | `-G Xcode -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos` |
| Android | The NDK's CMake toolchain file; the app must also include the Java bridge in `src/USB/platform/Android/java`. |
| Web | `emcmake cmake -S build/CMake -B build/CMake/out/web -DCMAKE_BUILD_TYPE=Release` |

[build/CMake/README.md](build/CMake/README.md) gives the full commands, options and requirements for every platform, and [build/CMake/PACKAGE-README.md](build/CMake/PACKAGE-README.md) describes the prebuilt release packages. qmake projects are still available in `build/QT`; FreeStick does not use or need Qt.

## Using FreeStick in your project

Add FreeStick to your CMake build and link the `FreeStick::FreeStick` target, which carries the include directory, the C++ requirement and the platform libraries:

```cmake
add_subdirectory(path/to/freestick/build/CMake freestick)
target_link_libraries(MyApp PRIVATE FreeStick::FreeStick)
```

Then `#include "freestick.h"`. The test harness is not built when FreeStick is included this way; set `FREESTICK_BUILD_HARNESS` to change that. FreeStick builds as a static library, except on Android, where it is a shared library.

## Controller mappings

HID controllers report numbered elements, not named buttons. FreeStick identifies each element as `(usage page << 16) | usage` and looks it up in the mapping for the controller's vendor and product ID: element `0x90001` (Button 1) might be `ButtonA` on one controller and `ButtonX` on another. Elements without a mapping are still reported, as unknown inputs with their raw values.

On the HID backends (macOS IOHID and WebHID), add or replace mappings at runtime with `FSUSBDeviceManager::addMapping` (single elements or value ranges, such as hat switch positions) and `removeMappings`; connected controllers pick up the change straight away.

The built-in HID mappings describe each controller's own HID reports as macOS sees them. On Windows, FreeStick reads Xbox-style controllers through XInput rather than HID.

## Web backend (experimental)

The web backend reads controllers two ways and lists each controller once where it can:

- **WebHID** (Chrome and Edge on desktop computers) reads the controller's HID reports with FreeStick's HID mappings. The user picks each controller once in the browser's chooser.
- **The Gamepad API** (most browsers, including Safari, Firefox and mobile browsers) lists a controller after one of its buttons is pressed. Its values are processed by the browser, so there are no raw values or HID usages, and only the browser's standard layout is mapped.

When a controller is visible through both, FreeStick pairs the two copies by vendor and product ID, by product name, or by button presses seen on both at the same time. A paired copy is hidden while its WebHID controller is mapped. Copies that cannot be told apart are marked, never merged.

On Windows, browsers describe WebHID devices through the Windows HID parser. FreeStick corrects the logical ranges that parser reports wrongly (1-bit buttons as 0..0, 16-bit maximums as -1). XInput controllers (Xbox controllers, and pads in XInput mode such as the Logitech F310 in X mode) are not HID devices: Windows gives WebHID a substitute layout with both triggers on one shared axis, no Guide button and no rumble. FreeStick leaves that layout unmapped, and the browser's XInput gamepad is the usable copy.

Pages must be served over HTTPS or from `localhost`. Linking requirements are in [build/CMake/README.md](build/CMake/README.md#web-library-experimental).

## Tested controllers

**macOS**

- Xbox 360 (wireless and wired)
- Xbox One (USB only)
- PlayStation DualShock 2 (with an HVG USB adapter only)
- PlayStation DualShock 3
- PlayStation DualShock 4
- SteelSeries Free
- SteelSeries 3GC
- Logitech F310 (XInput and DirectInput modes)
- Logitech F710 (XInput and DirectInput modes)
- Logitech Dual Action
- Game Elements Recoil
- Gtron Retro USB Super Classic Controller
- Gravis GamePad Pro (USB)

**Windows**

- All XInput controllers, including Xbox 360 (wireless and wired) and Xbox One (USB only)
- PlayStation DualShock 2 (with an HVG USB adapter only)
- SteelSeries Free
- SteelSeries 3GC
- Logitech F310 (XInput and DirectInput modes)
- Logitech F710 (XInput and DirectInput modes)
- Logitech Dual Action
- Game Elements Recoil
- Gtron Retro USB Super Classic Controller
- Gravis GamePad Pro (USB)

**Android**

- Any controller the operating system supports

**Web (experimental)**

- Logitech F310 in DirectInput mode through WebHID, in Chrome on macOS and Windows
- Any controller the browser lists through the Gamepad API with its standard layout; others are listed with unmapped buttons and axes
- On Windows, XInput controllers through the Gamepad API (Chrome lists them without vendor or product IDs)

## Documentation

- API reference: the [online docs](http://freestick.org/docs/), or generate them locally with Doxygen from the repository's `Doxyfile` (output in [doc](doc)).
- Build and packaging: [build/CMake/README.md](build/CMake/README.md).
- Changes: [ChangeLog.txt](ChangeLog.txt).

## Contributing

Contributions are welcome, especially new controller mappings, a Linux backend, and testing on hardware we do not have. Open an issue or pull request on [GitHub](https://github.com/AlanU/freestick), or contact AlanU.

## License

FreeStick is licensed under the [zlib license](https://opensource.org/licenses/Zlib): you may use it in any software, including commercial software, and alter and redistribute it freely, provided the origin is not misrepresented. See [LICENSE](LICENSE).
