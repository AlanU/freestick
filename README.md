<p align="center"><img src="doc/logo/freestick-logo.png" alt="FreeStick logo" width="600"></p>

# FreeStick

**A cross-platform game controller and joystick library for C++11.**

FreeStick reads game controllers with one API on every supported platform. It reports connect and disconnect events and named inputs, such as the A button or the left stick. Besides C++, it can be used from C, C#/.NET, Dart/Flutter, Python and Godot through [official bindings](#languages-and-engines).

FreeStick powers the controller support in the GameSalad engine. It has no dependencies beyond the platform SDK and is licensed under the [zlib license](#license).

> **Status:** macOS, iOS, tvOS, Android, Windows, Linux and the web are stable.

## Features

- **Several controller APIs at once, one device list.** Most platforms have more than one way to read controllers, and each sees different ones. FreeStick runs them side by side: IOKit HID and Game Controller on macOS, XInput and DirectInput on Windows, hidraw and evdev on Linux, WebHID and the Gamepad API in browsers. A modern Xbox or PlayStation controller and an older USB gamepad work together, through the same callbacks.
- **Standardized face buttons.** Face buttons are named by position, not by their printed label: the bottom button is always `ButtonA`, the right `ButtonB`, the left `ButtonX` and the top `ButtonY`. PlayStation Cross and Xbox A both arrive as `ButtonA`, so one control scheme fits every controller.
- **Hat switches become a D-pad.** Many HID controllers report their D-pad as a single hat switch value. FreeStick turns it into `DPadUp`, `DPadDown`, `DPadLeft` and `DPadRight` with separate press and release events.
- **Automatic dead zones.** Each stick learns its resting range when the controller connects, so a stick that rests slightly off-centre still reads as centred, with no per-controller tuning.
- **Hot-plug at any time.** Controllers can connect and disconnect while the application runs; each connection gets its own device ID and a connect or disconnect event.
- **Named inputs:** shoulders, triggers, sticks, stick buttons, D-pad, Start, Select and Home, with normalized values (-1 to 1), through one listener interface on every platform.
- **Built-in mappings** for [many controllers](#tested-controllers), and [community mappings](#controllers-without-a-built-in-mapping) for about a thousand more.
- **Rumble** where the platform and controller support it.
- **Small and portable:** C++11, built with CMake, no third-party libraries.

## Supported platforms

| Platform | Controller APIs | Status |
|---|---|---|
| macOS | IOKit HID (HID controllers), Game Controller (MFi controllers) | Stable |
| iOS, tvOS | Game Controller (MFi controllers) | Stable |
| Android, Fire TV | Android input devices, through a Java/JNI bridge | Stable |
| Windows | XInput and DirectInput | Stable |
| Web (WebAssembly) | WebHID and the Gamepad API, built with Emscripten | Stable |
| Linux | hidraw (HID controllers) and evdev (wired Xbox controllers, and HID controllers without hidraw access) | Stable |

On any other platform FreeStick builds with a NULL backend, so code that uses it still compiles and runs, without controllers.

On Linux, controllers work without any setup through evdev. For everything a HID controller reports (its raw values and HID usages), FreeStick reads `/dev/hidraw*`, which the user needs permission for: install your distribution's `steam-devices` package, or add a udev rule as [build/CMake/README.md](build/CMake/README.md) shows. The prebuilt Linux packages (x64 and ARM64) need Ubuntu 24.04 or later, or another distribution with glibc 2.39 or later; older systems can build FreeStick from source.

## Languages and engines

| Language or engine | Folder | Package | Example | Status |
|---|---|---|---|---|
| C++ | this repository | CMake, [release packages](https://github.com/AlanU/freestick/releases) | [Quick start](#quick-start), [examples/extension](examples/extension) | Stable |
| C | [bindings/c](bindings/c) | included in the release packages | [minimal.c](bindings/c/examples/minimal.c) | New in 1.1 |
| Dart and Flutter | [bindings/flutter](bindings/flutter) | `freestick` (pub.dev, not published yet) | [example app](bindings/flutter/example) | Preview |
| C# and .NET | [bindings/dotnet](bindings/dotnet) | `FreeStick` (NuGet, not published yet) | [Monitor](bindings/dotnet/examples/Monitor) | Preview |
| Python | [bindings/python](bindings/python) | `freestick` (PyPI, not published yet) | [monitor.py](bindings/python/examples/monitor.py) | Preview |
| Godot 4 | [bindings/godot](bindings/godot) | addon (Asset Library, not published yet) | [demo project](bindings/godot/project) | Preview |

Platform support differs by binding: for example, .NET and Python run on macOS, Windows and Linux, and Flutter and Godot also on iOS, Android and the web. [bindings/README.md](bindings/README.md) has the full table and which FreeStick version each binding includes.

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

The harness prints controller events as they happen; `--smoke-test` only checks that the library starts. Desktop builds also build the controller-free tests in `tests`; run them with `ctest --test-dir build/CMake/out/desktop-debug -C Debug`. On Windows, use a Visual Studio developer shell; the harness is then in `build/CMake/out/desktop-debug/Debug/`.

| Target | How to build |
|---|---|
| macOS, Windows, Linux | The commands above. Add `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` for a universal macOS build. |
| iOS | `-G Xcode -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos` |
| tvOS | `-G Xcode -DCMAKE_SYSTEM_NAME=tvOS -DCMAKE_OSX_SYSROOT=appletvos` |
| Android | The NDK's CMake toolchain file; the app must also include the Java bridge in `src/USB/platform/Android/java`. |
| Web | `emcmake cmake -S build/CMake -B build/CMake/out/web -DCMAKE_BUILD_TYPE=Release` |

[build/CMake/README.md](build/CMake/README.md) gives the full commands, options and requirements for every platform, and [build/CMake/PACKAGE-README.md](build/CMake/PACKAGE-README.md) describes the prebuilt release packages. qmake projects are still available in `build/QT`; FreeStick does not use or need Qt.

## Using FreeStick in your project

Prebuilt libraries are on the [Releases](https://github.com/AlanU/freestick/releases) page: one ZIP per platform (macOS, iOS, tvOS, an Apple XCFramework, Windows x64, x86 and ARM64, Linux x64 and ARM64, Android and the web), each with the headers and a README of what to link. Or build FreeStick from source with your project:

Add FreeStick to your CMake build and link the `FreeStick::FreeStick` target, which carries the include directory, the C++ requirement and the platform libraries:

```cmake
add_subdirectory(path/to/freestick/build/CMake freestick)
target_link_libraries(MyApp PRIVATE FreeStick::FreeStick)
```

Then `#include "freestick.h"`. The test harness, tests and examples are not built when FreeStick is included this way; set `FREESTICK_BUILD_HARNESS`, `FREESTICK_BUILD_TESTS` or `FREESTICK_BUILD_EXAMPLES` to change that. FreeStick builds as a static library, except on Android, where it is a shared library.

### Upgrading from 0.0.5

C++ code written for 0.0.5 builds without changes; recompile it with the new headers. The listener interface, the input names and their numbers, and the range of values are the same, including the pressure Game Controller reports for buttons (0 to 1). What an application can notice:

| Since | Platform | Change |
|---|---|---|
| 1.0.0 | Android | `getNewInputValue()` was reversed for buttons, -1 pressed and 1 released. It is now 1 pressed and -1 released. D-pads read as an axis are 1 pressed and 0 released, as before (in 1.0.0, -1 released). `onButtonDown` and `onButtonUp` are the same. |
| 1.0.0 | Android | `getControlID()` is different for sticks, triggers and D-pads read as an axis, so that it no longer matches a key code. |
| 1.0.0 | Android | Use the `FreestickDeviceManager.java` of the same version. The methods your activity calls are the same. |
| 1.0.0 | iOS, macOS | The Home button reaches the application, where the system allows it. |
| 1.0.0 | macOS | Controllers Game Controller knows only as generic HID devices are read through IOKit HID: their triggers rest at -1 and their released buttons are -1, not 0. |
| 1.1.0 | macOS | Many controllers without a built-in mapping now get [named inputs](#controllers-without-a-built-in-mapping) instead of `onUnknownChanged`. Call `setFallbackMappings(FSFallbackNone)` to keep the old behaviour. |
| 1.1.0 | macOS, Windows | Dead zones: a stick that is moved while it connects no longer gets a wrong one. |
| 1.1.0 | macOS, Windows | HVG Twin PS2 adapter: `ButtonX` and `ButtonY` were swapped. |

## Controller mappings

HID controllers report numbered elements, not named buttons. FreeStick identifies each element as `(usage page << 16) | usage` and looks it up in the mapping for the controller's vendor and product ID: element `0x90001` (Button 1) might be `ButtonA` on one controller and `ButtonX` on another. Elements without a mapping are still reported, as unknown inputs with their raw values.

On the HID backends (macOS IOKit HID, Linux hidraw and WebHID), add or replace mappings at runtime with `FSUSBDeviceManager::addMapping` (single elements or value ranges, such as hat switch positions) and `removeMappings`; connected controllers pick up the change straight away.

### Controllers without a built-in mapping

When neither the application, FreeStick, the platform nor a mapping provider has a mapping for a HID controller (macOS IOKit HID, Linux hidraw and WebHID), FreeStick tries two more things:

1. **The community list.** FreeStick includes a list of about a thousand controllers made from [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB), the mapping database SDL games use, filtered and converted to FreeStick's form. FreeStick has not tested these controllers. Where entries for one controller disagree about a button, that button is left unmapped. An entry that names a button, stick or hat switch the connected controller does not have is not used.
2. **The controller's own description.** For a controller on no list, FreeStick maps only the controls whose meaning is certain enough: a hat switch or D-pad buttons, the X and Y axes as the left stick when the D-pad is somewhere else, Start, Select, Home and main menu buttons by their HID usages, and an accelerator and brake as triggers. Not used with WebHID, where the browser's own gamepad already has these.

Everything else stays an unknown input. A controller that calls a button "Button 3" does not say where that button is, so FreeStick does not guess; `FSElementLabel` (`common/FSElementLabel.h`) gives its name to show the user: "Button 3", "X axis", "Hat switch".

`getMappingSource` and the capabilities say which was used (`FSMappingCommunity`, `FSMappingAutomatic`), so an application can tell the user that a mapping is unverified. `setFallbackMappings` turns either or both off, and a mapping added with `addMapping` always wins.

**A newer list.** An application can give FreeStick a newer copy of the list at any time: download [gamecontrollerdb.txt](https://raw.githubusercontent.com/mdqinc/SDL_GameControllerDB/master/gamecontrollerdb.txt) (or ship it) and pass its text to `loadCommunityMappings`. FreeStick does not use the network itself. To build FreeStick without the bundled list (about 28 KB), set the CMake option `FREESTICK_COMMUNITY_MAPPINGS` to `OFF`; iOS, tvOS and Android builds never include it, as the platform maps controllers there.

Is a controller mapped wrongly or missing? Corrections to the list are welcome at SDL_GameControllerDB, where SDL games benefit too; [tools/community-mappings](tools/community-mappings) describes how FreeStick's copy is made and updated.

### Input names

`FSDeviceInput` names follow an Xbox-style layout. This is where each one usually sits on Xbox and PlayStation controllers:

<img src="doc/images/input-names-xbox.svg" alt="FSDeviceInput names on an Xbox controller" width="100%">

<img src="doc/images/input-names-playstation.svg" alt="FSDeviceInput names on a PlayStation (DualSense) controller" width="100%">

| FSDeviceInput | Xbox | PlayStation (DualSense / DualShock 4) |
|---|---|---|
| `ButtonA` / `ButtonB` / `ButtonX` / `ButtonY` | A / B / X / Y | Cross / Circle / Square / Triangle |
| `LeftShoulder` / `RightShoulder` | LB / RB | L1 / R1 |
| `LeftShoulder2` / `RightShoulder2` | LT / RT (digital) | L2 / R2 (digital) |
| `Trigger1` / `Trigger2` | LT / RT (analog) | L2 / R2 (analog) |
| `ButtonSelect` / `ButtonStart` | View / Menu | Create (Share on DS4) / Options |
| `ButtonCenter` | Xbox button | PS button |
| `ButtonMisc1` | Share (Xbox Series) | Microphone (DualSense) |
| `ButtonHome` | | Touchpad click |
| `Axis1Button` / `Axis2Button` | LS / RS (stick press) | L3 / R3 |
| `XAxis`, `YAxis` / `XAxis2`, `YAxis2` | Left / right stick | Left / right stick |
| `DPadUp` … `DPadRight` | D-pad | D-pad |
| `Button12` … `Button24` | Extra controls, such as Elite paddles | Extra controls, such as Edge back buttons |
| `CombinedTriggers`, `CombinedTriggersReversed` | One axis for both triggers (DirectInput, Windows' XInput HID view); reported as `Trigger1` and `Trigger2`. A last resort for views that report triggers this way. | |

`ButtonMisc1` follows SDL's `SDL_GAMEPAD_BUTTON_MISC1`: the extra button below the centre, whatever it does on a given controller (Xbox Series Share, DualSense microphone, Switch Pro Capture).

The built-in HID mappings describe each controller's own HID reports as macOS sees them. On Windows, FreeStick reads Xbox-style controllers through XInput rather than HID.

## Extensions, raw input and capabilities

Every device manager implements `IFSDeviceManager` (`Interfaces/IFSDeviceManager.h`), so code that works with controllers can be written once for every platform. Beyond the listener interface it offers:

- **Capabilities.** `getDeviceCapabilities` and `getElementCapabilities` report what FreeStick knows about a connected controller: its controller API, vendor and product ID, names, buttons, axes, hats and triggers, each element's range and HID usage, the inputs it is mapped to, rumble support, and where the mapping comes from. Every piece of information says where it came from (`FSInfoSource`: the device, the platform, a mapping, or a stand-in value such as the IDs XInput does not give). Nothing is guessed: what a platform does not report is `FSInfoUnknown`.
- **Raw input.** An `IFSRawInputListener` receives element values as the backend reads them, before mapping, dead zones and normalization, with the element's range and the platform's input time where it is known. IOKit HID, hidraw, WebHID and DirectInput report device values; evdev reports the kernel driver's values; XInput and the browser's Gamepad API report values their platform processed; Game Controller and Android report no raw values.
- **Mapping providers.** An `IFSMappingProvider` supplies a mapping for a controller FreeStick has none for. FreeStick resolves a controller's mapping in this order: a mapping the application added with `addMapping`, then a built-in mapping or the platform's own (Game Controller, XInput, Android, Linux's gamepad drivers, the browser's standard layout), then the registered providers in order, then the [community list and the controller's own description](#controllers-without-a-built-in-mapping), and otherwise no mapping, with elements reported as unknown inputs. `getMappingSource` tells which applied.
- **Extensions.** An `IFSExtension` packages listeners and providers: the manager calls its `attach` when it is added with `addExtension` and its `detach` when it is removed or the manager is destroyed. Extensions are compiled in (no plug-in loading) and checked against `FREESTICK_EXTENSION_INTERFACE_VERSION`.

A manager belongs to the thread that calls `init()` and `update()`; every call and callback happens on that thread, and FreeStick takes no locks. [examples/extension](examples/extension) is a small extension that prints each controller's capabilities and counts its input.

## C API and language bindings

[bindings/c](bindings/c) is a C interface to FreeStick for C programs and for languages that call C (FFI, P/Invoke, WebAssembly); FreeStick's CMake build and release packages include it. Built on it: FreeStick for Flutter ([bindings/flutter](bindings/flutter), the `freestick` package), for .NET ([bindings/dotnet](bindings/dotnet)), for Python ([bindings/python](bindings/python)) and for Godot ([bindings/godot](bindings/godot), a GDExtension addon), all previews. [bindings/README.md](bindings/README.md) lists the bindings, their versions and which FreeStick version each works with.

## Web backend

The web backend reads controllers two ways and lists each controller once where it can:

- **WebHID** (Chrome and Edge on desktop computers) reads the controller's HID reports with FreeStick's HID mappings. The user picks each controller once in the browser's chooser.
- **The Gamepad API** (most browsers, including Safari, Firefox and mobile browsers) lists a controller after one of its buttons is pressed. Its values are processed by the browser, so there are no raw values or HID usages, and only the browser's standard layout is mapped.

When a controller is visible through both, FreeStick pairs the two copies by vendor and product ID, by product name, or by button presses seen on both at the same time. A paired copy is hidden while its WebHID controller is mapped. Copies that cannot be told apart are marked, never merged.

On Windows, browsers describe WebHID devices through the Windows HID parser. FreeStick corrects the logical ranges that parser reports wrongly (1-bit buttons as 0..0, 16-bit maximums as -1). XInput controllers (Xbox controllers, and pads in XInput mode such as the Logitech F310 in X mode) are not HID devices: Windows gives WebHID a substitute layout with both triggers on one shared axis, no Guide button and no rumble. FreeStick maps that layout the same way for every such controller, splitting the shared trigger axis into two triggers, so the controller works as soon as the page opens. The browser lists its XInput gamepad only after a button is pressed; from then on that gamepad, with separate triggers and the Guide button, replaces the WebHID view.

Pages must be served over HTTPS or from `localhost`. Linking requirements are in [build/CMake/README.md](build/CMake/README.md#web-library).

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

**Linux**

- Logitech F310 (XInput and DirectInput modes)
- Xbox Series X|S (USB), with rumble

**Android**

- Any controller the operating system supports

**Web**

- Logitech F310 in DirectInput mode through WebHID, in Chrome on macOS and Windows
- Any controller the browser lists through the Gamepad API with its standard layout; others are listed with unmapped buttons and axes
- On Windows, XInput controllers through the Gamepad API (Chrome lists them without vendor or product IDs)

## Documentation

- API reference: the [online docs](https://freestick.org/), built from `master` by GitHub Actions. To build them locally, run `doxygen Doxyfile` from the repository root (output in `doc/html`).
- Build and packaging: [build/CMake/README.md](build/CMake/README.md).
- Changes: [ChangeLog.txt](ChangeLog.txt).

## Contributing

Contributions are welcome, especially new controller mappings, a Linux backend, and testing on hardware we do not have. Open an issue or pull request on [GitHub](https://github.com/AlanU/freestick), or contact AlanU.

## License

FreeStick is licensed under the [zlib license](https://opensource.org/licenses/Zlib): you may use it in any software, including commercial software, and alter and redistribute it freely, provided the origin is not misrepresented. See [LICENSE](LICENSE).

The community list of controller mappings is an altered version of [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB), copyright Sam Lantinga and also under the zlib license; its notice is in [src/USB/common/FSCommunityMappingData.cpp](src/USB/common/FSCommunityMappingData.cpp). FreeStick does not contain or need SDL.
