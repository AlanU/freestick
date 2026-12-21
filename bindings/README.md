# FreeStick bindings

FreeStick's official bindings for other languages. Each binding uses the
FreeStick core from this repository through the C API, and is versioned on its
own.

| Binding | Folder | Version | Status |
| --- | --- | --- | --- |
| C API | [c](c) | 1.0.0 | New in FreeStick 1.1 |
| FreeStick for Flutter (`freestick`) | [flutter](flutter) | 0.1.0 | Preview; not published yet |
| FreeStick for .NET (`FreeStick` on NuGet) | [dotnet](dotnet) | 0.1.0 | Preview; not published yet |
| FreeStick for Python (`freestick` on PyPI) | [python](python) | 0.1.0 | Preview; not published yet |
| FreeStick for Godot (a GDExtension addon) | [godot](godot) | 0.1.0 | Preview; not published yet |

## Compatibility

| Binding | Version | C API | FreeStick core | Requires |
| --- | --- | --- | --- | --- |
| FreeStick for Flutter | 0.1.0 | 1.0 | 1.0.0 with the 1.1 changes (unreleased) | Flutter 3.50 or later, Dart 3.14 or later (tested with Flutter 3.50.1) |
| FreeStick for .NET | 0.1.0 | 1.0 | 1.0.0 with the 1.1 changes (unreleased) | .NET 8 or later |
| FreeStick for Python | 0.1.0 | 1.0 | 1.0.0 with the 1.1 changes (unreleased) | Python 3.11 or later |
| FreeStick for Godot | 0.1.0 | 1.0 | 1.0.0 with the 1.1 changes (unreleased) | Godot 4.3 or later |

A binding works with the C API major version it lists and any later minor
version of it. Every binding carries its own copy of FreeStick, so its
FreeStick version is fixed by the binding's version: the Flutter package and
the Python source distribution include FreeStick's sources
(`native/MANIFEST.json` records the version), and the .NET package, the Python
wheels and the Godot addon include libraries built from them.

## Platforms

| Platform | C API | Flutter | .NET | Python | Godot |
| --- | --- | --- | --- | --- | --- |
| macOS | IOHID and GameController | Yes | Yes (universal) | Yes (universal) | Yes (universal) |
| iOS | GameController (no controller input in the simulator) | Yes | No | No | No |
| Android | Android input devices (the app forwards input from its Activity) | Yes | No | No | No |
| Windows | XInput and DirectInput | Builds; not yet tested with controllers | x64, x86, ARM64; not yet tested with controllers | x64, x86, ARM64; not yet tested with controllers | x64, ARM64; not yet tested with controllers |
| Web | WebHID and the Gamepad API (browser module) | Yes | No | No | No |
| tvOS | GameController | No | No | No | No |
| Linux | hidraw and evdev (alpha; hidraw needs a udev rule for `/dev/hidraw*`) | No | x64, ARM64: not yet tested with the hidraw backend | x64, ARM64: not yet tested with the hidraw backend | x64, ARM64: not yet tested with the hidraw backend |

On Linux the .NET package, the Python wheels and the Godot addon build, load
and run, so a program can ship for Linux now, but they find no controllers
until FreeStick's Linux backend is finished.

Programs without a frame loop (console programs, scripts) call
`freestick_wait` (in Python `wait()`, in .NET `Wait()`), which returns when
there are events. On macOS it also runs the main run loop, through which
controller input arrives.
