# FreeStick bindings

FreeStick's official bindings for other languages, built on the C API. Each
binding uses the FreeStick core from this repository and is versioned on its
own.

| Binding | Folder | Version | Status |
| --- | --- | --- | --- |
| C API | [c](c) | 1.0.0 | New in FreeStick 1.1 |
| FreeStick for Flutter (`freestick`) | [flutter](flutter) | 0.1.0 | Preview; not published yet |

## Compatibility

| FreeStick for Flutter | C API | FreeStick core | Flutter and Dart |
| --- | --- | --- | --- |
| 0.1.0 | 1.0 | 1.0.0 with the 1.1 changes (unreleased) | Flutter 3.50 or later, Dart 3.14 or later (tested with Flutter 3.50.1) |

A binding works with the C API major version it lists and any later minor
version of it. The FreeStick for Flutter package includes FreeStick's sources
and builds them with the app, so its FreeStick version is fixed by the
package version (`native/MANIFEST.json` in the package records it).

## Platforms

| Platform | C API | FreeStick for Flutter |
| --- | --- | --- |
| macOS | IOHID and GameController | Yes |
| iOS | GameController (no controller input in the simulator) | Yes |
| Android | Android input devices (the app forwards input from its Activity) | Yes |
| Windows | XInput and DirectInput | Build files included; not yet built or tested |
| Web | WebHID and the Gamepad API (browser module) | Yes |
| tvOS | GameController | No |
| Linux | No controller input yet (the NULL backend) | No |
