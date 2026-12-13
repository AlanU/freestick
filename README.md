# FreeStick is a Cross Platform Joystick and Gamepad Library written in C++ 11 #

### Requirements ###
* [CMake](https://cmake.org) 3.21 or newer - the main build system (see [build/CMake/README.md](build/CMake/README.md))
* A C++11 compiler and the SDK for the target platform
* [Qmake](http://qt-project.org) projects are still available in `build/QT`. The Qt framework is NOT a requirement and is NOT used in this library.

### Getting started ###
Build the library and the command line test harness from the repository root:

```sh
cmake -S build/CMake -B build/CMake/out/desktop-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/CMake/out/desktop-debug --parallel
build/CMake/out/desktop-debug/CommandLineHarness
```

[build/CMake/README.md](build/CMake/README.md) covers Windows, Android, iOS, the web, release packages and adding FreeStick to another CMake project.

There is a NULL device if you wish to build and test the code on an unsupported platform.

### Platforms ###

| Platform | Backend | Status |
|---|---|---|
| macOS | IOHID, plus GameController for MFi controllers | Alpha |
| iOS / tvOS | GameController (MFi) | Alpha |
| Android / Fire TV | Android input devices (Java/JNI) | Alpha |
| Windows | XInput and DirectInput | Alpha |
| Linux | NULL backend only (no controller support yet) | Builds |
| Web (WebAssembly) | WebHID and the Gamepad API, built with Emscripten | **Experimental** |

The web backend has two parts. WebHID, which Chrome and Edge support on desktop computers, reads the controller's HID reports with the same mappings as macOS; the user must pick each controller once in the browser's chooser. The Gamepad API, which most browsers support (including Safari and Firefox), lists a controller after one of its buttons is pressed; its values are already processed by the browser, so they carry no HID usages, and only the browser's standard layout is mapped. A controller open through WebHID is not listed twice. The page must be served over HTTPS (or from localhost).

We are looking for contributors. Contact AlanU for more information

### Documentation ###
See the [online docs](http://freestick.org/docs/) or the [doc](doc) folder in the repo for more documentation.

### License ###
FreeStick is licensed under the [Zlib license]( http://opensource.org/licenses/Zlib)

### Other Mirrors ###
[GitHub mirror](https://github.com/AlanU/freestick)(may be out of date with this repo)


### Example ###
Create a device manager and call init.

Derive your class that is going to proceess joystick events from IFSJoystickListener and implement the interface funtions

Then register your class with the Device Manager for the call back you are intrested in

```c++
#include "freestick.h"
    class JoystickEventHandler: public IFSJoystickListener
    {
       public:
           JoystickEventHandler(){}
           ~JoystickEventHandler(){}
           virtual void onButtonDown(freestick::FSDeviceInputEvent event) {}
           virtual void onButtonUp(freestick::FSDeviceInputEvent event) {}
           virtual void onStickMove(freestick::FSDeviceInputEvent event) {}
           virtual void onDisconnect(freestick::FSBaseEvent event){}
           virtual void onConnect(freestick::FSBaseEvent event){}
    };

   void main()
   {
        JoystickEventHandler handler;
        FreeStickDeviceManager deviceManager;
        deviceManager.init();
        deviceManager.ListenForAllJoysticksForEventTypes(FS_JOYSTICK_CONNECTED_EVENT | FS_JOYSTICK_DISCONNECT_EVENT |  FS_BUTTON_EVENT | FS_AXIS_EVENT | FS_TRIGGER_EVENT , handler);
   }
```

## Supports the Following Controllers ##

**Mac:**

* Xbox 360 Wireless and Wired
* Xbox One (USB Only)
* PlayStation Dualshock 2 (with HVG USB adapter Only)
* PlayStation Dualshock 3
* PlayStation Dualshock 4
* Steelseries Free
* Steelseries 3GC 
* Logitech F310 (Xinput and Direct Input mode)
* Logitect F710 (Xinput and Direct Input mode)
* Logitect Dual Action
* Game Elements Recoil
* Gtron Retro USB Super Classic Controller
* Gravis GamePad Pro (USB)

**Window:**

* All Xinput controllers
* Xbox 360 Wireless and Wired
* Xbox One (USB Only)
* PlayStation Dualshock 2 (with HVG USB adapter Only)
* Steelseries Free
* Steelseries 3GC 
* Logitech F310 (Xinput and Direct Input mode)
* Logitect F710 (Xinput and Direct Input mode)
* Logitect Dual Action
* Game Elements Recoil
* Gtron Retro USB Super Classic Controller
* Gravis GamePad Pro (USB)

**Android:**

* Any controller supported by the OS

**Web (experimental):**

* HID game controllers the browser allows through WebHID (Chrome and Edge). Controllers use the same HID mappings as macOS.
* Controllers the browser lists through the Gamepad API. Controllers with the browser's standard layout are mapped; others are listed with unmapped buttons and axes.