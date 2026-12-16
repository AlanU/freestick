<p align="center"><img src="doc/logo/freestick-logo.png" alt="FreeStick logo" width="600"></p>

# FreeStick

**A cross-platform game controller and joystick library for C++11.**

FreeStick reads game controllers with one API on every supported platform. It reports connect and disconnect events and named inputs, such as the A button or the left stick.

FreeStick powers the controller support in the GameSalad engine. It has no dependencies beyond the platform SDK and is licensed under the [zlib license](#license).

> **Status:** macOS, iOS, tvOS, Android and Windows are stable. Linux and the web are in alpha.

## Features

- **Several controller APIs at once, one device list.** Most platforms have more than one way to read controllers, and each sees different ones. FreeStick runs them side by side: IOHID and GameController on macOS, XInput and DirectInput on Windows, WebHID and the Gamepad API in browsers. A modern Xbox or PlayStation controller and an older USB gamepad work together, through the same callbacks.
- **Standardized face buttons.** Face buttons are named by position, not by their printed label: the bottom button is always `ButtonA`, the right `ButtonB`, the left `ButtonX` and the top `ButtonY`. PlayStation Cross and Xbox A both arrive as `ButtonA`, so one control scheme fits every controller.
- **Hat switches become a D-pad.** Many HID controllers report their D-pad as a single hat switch value. FreeStick turns it into `DPadUp`, `DPadDown`, `DPadLeft` and `DPadRight` with separate press and release events.
- **Automatic dead zones.** Each stick learns its resting range when the controller connects, so a stick that rests slightly off-centre still reads as centred, with no per-controller tuning.
- **Hot-plug at any time.** Controllers can connect and disconnect while the application runs; each connection gets its own device ID and a connect or disconnect event.
- **Named inputs:** shoulders, triggers, sticks, stick buttons, D-pad, Start, Select and Home, with normalized values, through one listener interface on every platform.
- **Built-in mappings** for [many controllers](#tested-controllers).
- **Rumble** where the platform and controller support it.
- **Small and portable:** C++11, built with CMake, no third-party libraries.

## Supported platforms

| Platform | Controller APIs | Status |
|---|---|---|
| macOS | IOHID (HID controllers), GameController (MFi controllers) | Stable |
| iOS, tvOS | GameController (MFi controllers) | Stable |
| Android, Fire TV | Android input devices, through a Java/JNI bridge | Stable |
| Windows | XInput and DirectInput | Stable |
| Web (WebAssembly) | WebHID and the Gamepad API, built with Emscripten | Alpha |
| Linux | NULL backend for now (no controller input yet) | Alpha |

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

### Input names

`FSDeviceInput` names follow an Xbox-style layout. This is where each one usually sits on Xbox and PlayStation controllers:

```
        LeftShoulder2 / Trigger1                       RightShoulder2 / Trigger2
           (LT / L2)                                          (RT / R2)
        LeftShoulder (LB / L1)                         RightShoulder (RB / R1)
      .-------------------------------------------------------------------.
     /   ButtonSelect      ButtonCenter (Xbox / PS)      ButtonStart        \
    |    (View / Create)                                (Menu / Options)     |
    |                       ButtonMisc1                        ButtonY       |
    |   XAxis/YAxis      (Share / microphone)          ButtonX     ButtonB   |
    |   Axis1Button                                            ButtonA       |
    |   (left stick)        DPadUp                                           |
    |               DPadLeft    DPadRight          XAxis2/YAxis2             |
    |                      DPadDown                Axis2Button (right stick) |
     \                                                                      /
      '-------------------------------------------------------------------'
```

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

## Web backend (alpha)

The web backend reads controllers two ways and lists each controller once where it can:

- **WebHID** (Chrome and Edge on desktop computers) reads the controller's HID reports with FreeStick's HID mappings. The user picks each controller once in the browser's chooser.
- **The Gamepad API** (most browsers, including Safari, Firefox and mobile browsers) lists a controller after one of its buttons is pressed. Its values are processed by the browser, so there are no raw values or HID usages, and only the browser's standard layout is mapped.

When a controller is visible through both, FreeStick pairs the two copies by vendor and product ID, by product name, or by button presses seen on both at the same time. A paired copy is hidden while its WebHID controller is mapped. Copies that cannot be told apart are marked, never merged.

On Windows, browsers describe WebHID devices through the Windows HID parser. FreeStick corrects the logical ranges that parser reports wrongly (1-bit buttons as 0..0, 16-bit maximums as -1). XInput controllers (Xbox controllers, and pads in XInput mode such as the Logitech F310 in X mode) are not HID devices: Windows gives WebHID a substitute layout with both triggers on one shared axis, no Guide button and no rumble. FreeStick maps that layout the same way for every such controller, splitting the shared trigger axis into two triggers, so the controller works as soon as the page opens. The browser lists its XInput gamepad only after a button is pressed; from then on that gamepad, with separate triggers and the Guide button, replaces the WebHID view.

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

**Web (alpha)**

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
