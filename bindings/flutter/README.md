# FreeStick for Flutter

Game controllers and joysticks for Flutter apps on Android, iOS, macOS,
Windows and the web, through the [FreeStick](https://github.com/AlanU/freestick)
C++ library. FreeStick maps each controller to named inputs (A, B, the
D-pad, sticks, triggers, …) with normalized values, and reports what it knows
about the controller and where that information comes from.

> Preview (0.1.0). The API may change before 1.0.

## Features

- Controller discovery, connection and disconnection events, with a
  connection number that is never reused.
- Identification: the controller API in use, vendor and product ID, names,
  and the source of each value (the device, the platform, a mapping, or a
  stand-in where the platform gives none).
- Capabilities: buttons, axes, hats and triggers, each element's range and HID
  usage, the named inputs mapped to it, rumble support.
- Input events with named inputs and normalized values, and optional raw
  element values before mapping.
- The current state of every named input (`inputStates`), also after events
  were lost.
- Mappings by vendor and product ID for controllers FreeStick does not know.
- A community list of about a thousand more controllers, with clear names
  ("Button 3") for controls nothing has a mapping for.
- Rumble, with separate weak and strong motors where the platform allows it.

## Platforms

| Platform | Reads controllers through | Notes |
| --- | --- | --- |
| Android | Android input devices | The app's Activity must forward controller input (below). |
| iOS | Game Controller | Controllers are not available in the simulator. |
| macOS | IOKit HID and Game Controller | |
| Windows | XInput and DirectInput | Builds; not yet tested with controllers. |
| Web | WebHID and the Gamepad API | A WebAssembly module, included in the package. |

Linux is not supported yet.

What each platform reports differs, and FreeStick says so instead of
guessing: `ControllerInfo` gives the source of every value
(`InfoSource`), and a value a platform does not report is
`InfoSource.unknown`. For example, the browser's Gamepad API and Apple's
Game Controller framework report processed values, not the controller's raw
reports, and Game Controller reports no raw values at all.

## Getting started

```dart
import 'package:freestick/freestick.dart';

final freestick = await FreeStick.open();

// Once per frame (a Ticker, for example):
freestick.update();
for (final event in freestick.readEvents()) {
  switch (event) {
    case ControllerConnected(:final deviceId):
      final info = freestick.controller(deviceId)!;
      print('${info.name} via ${info.api.label}');
    case InputChanged(:final input, :final action, :final value):
      print('$input ${action.name} $value');
    default:
  }
}

await freestick.close();
```

Open FreeStick from the root isolate: it must run on the platform thread on
Apple platforms and Android, which Flutter merges with the UI thread.

Hot reload keeps FreeStick open. A hot restart does not run `close`; in debug
builds the first `FreeStick.open` after a hot restart closes the instances
the earlier run left open, and prints how many.

### Values

Sticks are -1 (left, up) to 1. Triggers are 0 at rest to 1 fully pressed.
Buttons are 0 when released and 1 when pressed; on Apple devices, a
pressure-sensitive button reports how hard it is pressed, between 0 and 1. Each
stick learns its resting dead zone in the first second or so after it connects,
and most backends report 0 for it until then.

### Controllers FreeStick does not know

On macOS and with WebHID, a controller without a built-in mapping gets one
from a community list (`MappingSource.community`) or, for the controls that
are clear from its own description, an automatic one
(`MappingSource.automatic`). Neither has been checked by FreeStick, so an app
may want to say so. Controls without a mapping have an `ElementInfo.label`
such as "Button 3".

The list comes with FreeStick. To use a newer one, download it and pass its
text to FreeStick:

```dart
// With package:http, for example. FreeStick does not use the network itself.
final response = await http.get(Uri.parse(
    'https://raw.githubusercontent.com/mdqinc/SDL_GameControllerDB/master/gamecontrollerdb.txt'));
if (response.statusCode == 200) freestick.loadCommunityMappings(response.body);
```

`FreeStick.open(communityMappings: false, automaticMappings: false)` turns
both off.

### Android

Android delivers controller input to the Activity. Forward it to FreeStick in
your `MainActivity`:

```java
import android.view.KeyEvent;
import android.view.MotionEvent;
import io.flutter.embedding.android.FlutterActivity;
import org.freestick.flutter.FreeStickPlugin;

public class MainActivity extends FlutterActivity {
    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        return FreeStickPlugin.dispatchKeyEvent(event) || super.dispatchKeyEvent(event);
    }

    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent event) {
        return FreeStickPlugin.dispatchGenericMotionEvent(event) || super.dispatchGenericMotionEvent(event);
    }
}
```

The plugin declares the `VIBRATE` permission for controller rumble.

### Web

The package loads FreeStick's WebAssembly module from its assets when you
call `FreeStick.open`; change `FreeStick.webModuleUrl` to load it from
elsewhere. Browsers show a controller to the page only after one of its
buttons is pressed. In Chrome and Edge, `requestDevices()` (called from a
button press) shows the WebHID chooser, which gives FreeStick the controller's
own reports: more detail and raw values.

## The example

[example/](example) lists the connected controllers with their
identification, capabilities and live inputs.

## Building from the FreeStick repository

The package compiles FreeStick from source. In the repository, the sources
are copied into the package by a script; run it before using the package from
a checkout:

```sh
python3 bindings/flutter/tool/prepare_package.py          # FreeStick sources
python3 bindings/flutter/tool/prepare_package.py --web    # + the browser module (needs Emscripten)
```

`native/MANIFEST.json` records the FreeStick version and commit the package
was assembled from.

## License

zlib. See [LICENSE](LICENSE). The bundled FreeStick sources keep their
notices, including Apple's sample code licence for the macOS IOHID helpers and the
SDL_GameControllerDB licence (zlib) for the community list of mappings.
