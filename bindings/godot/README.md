# FreeStick for Godot

Game controllers and joysticks for Godot 4 games, through the
[FreeStick](https://github.com/AlanU/freestick) C++ library: a `FreeStick`
node that maps each controller to named inputs (A, B, the D-pad, sticks,
triggers, …) with normalized values, describes the controller and its
controls, reports raw values, and vibrates.

> Preview (0.1.0). The API may change before 1.0.

```gdscript
extends Node

@onready var controllers: FreeStick = $FreeStick


func _ready() -> void:
	controllers.controller_connected.connect(func(id): print(controllers.get_controller(id).name))
	controllers.input_pressed.connect(_on_input_pressed)


func _on_input_pressed(id: int, input: FreeStick.ControllerInput) -> void:
	if input == FreeStick.INPUT_A:
		controllers.vibrate(id, 0.3, 0.6, 0.25)


func _process(delta: float) -> void:
	for id in controllers.get_device_ids():
		position.x += controllers.get_value(id, FreeStick.INPUT_LEFT_X) * 200.0 * delta
```

## Platforms

| Platform | Controllers through | Tested in Godot |
| --- | --- | --- |
| macOS 12 or later (Apple silicon and Intel) | IOKit HID and Game Controller | Editor and exported app; no controllers yet |
| Windows (x86-64 and ARM64) | XInput and DirectInput | Builds; not run in Godot yet |
| Linux (x86-64 and ARM64) | hidraw and evdev | Loads; no controllers yet |
| Web | WebHID and the browser's Gamepad API | Chrome, with simulated controllers |
| Android 7 or later (ARM and x86) | InputDevice | Emulator (ARM64), with a virtual controller |
| iOS 14 or later | Game Controller | Exports and builds; not run on a device yet |

Godot 4.3 or later.

## Installing

Not in the Asset Library yet. Build the addon (see Development), then copy
`project/addons/freestick` into your project's `addons/` folder, or unpack the
ZIP file `tool/package.py --zip` writes into your project.

Copying the folder is enough for computers, browsers and iOS. For Android,
also turn on the FreeStick plugin (see [Exporting](#exporting)).

## Using it

Add a `FreeStick` node to a scene, or make a scene with one an autoload. It
starts when it enters the tree and stops when it leaves; it does not run in
the editor. Each frame, before your nodes process, it emits a signal for each
thing the controllers did, and it keeps running while the game is paused.
Several `FreeStick` nodes can run at once. Call it from the main thread.

**Signals:** `controller_connected(device_id)` (also for controllers already
connected when the node starts), `controller_disconnected(device_id)`,
`input_pressed(device_id, input)`, `input_released(device_id, input)`,
`input_moved(device_id, input, value)`,
`unmapped_input(device_id, element_id, value)`,
`raw_input_changed(device_id, element_id, value, minimum, maximum)` (with
`raw_input = true`) and `events_lost(count)`.

**Polling:** `is_pressed(device_id, input)` and `get_value(device_id, input)`.

**Describing a controller:** `get_device_ids()`, `get_controller(device_id)`
(a Dictionary: name, vendor and product IDs and where they came from, API,
inputs, mapping source, vibration support, …) and `get_elements(device_id)`
(every button, axis and hat, with range and HID usage). The editor's help
(search for FreeStick) lists every key and constant.

**Browsers.** `can_request_controller()` and `request_controller()`: see
[Web](#web).

**Values.** Sticks are -1 (left, up) to 1. Triggers are 0 at rest to 1 fully
pressed. Buttons are 0 when released and 1 when pressed; on Apple devices, a
pressure-sensitive button reports how hard it is pressed, between 0 and 1. The
changes arrive as `input_moved`.

**Identity.** A device ID can be given to another controller after the first
disconnects; the `connection` number in `get_controller()` is never reused.

**Errors.** Calls that can fail return an `Error`: `ERR_DOES_NOT_EXIST` for a
controller that is not connected, `ERR_UNAVAILABLE` for something the
controller or platform cannot do. Asking about a controller that has
disconnected is not an error: `get_controller()` returns an empty Dictionary.

### FreeStick and Godot's own input

FreeStick reads controllers itself; Godot's `Input` keeps working alongside
it. FreeStick does not drive Godot's input actions (`InputMap`): use its
signals, or call `Input.parse_input_event()` from them if you want actions.

A controller that also moves the focus of Godot's user interface comes from
Godot, not FreeStick: Godot's `ui_*` actions have controller buttons by
default. Remove those events from the input map, or set the controls'
`focus_mode` to none, when a game handles the controller through FreeStick.

## Exporting

The demo in `project/` has a preset for each platform. The addon's libraries
are added to exports without further steps, except as described here.

### Web

In the export preset, turn on **Extensions Support**. Leave **Thread Support**
off unless you need it: without it the exported game needs no special server
settings, and any static host that serves HTTPS works, GitHub Pages included.
With thread support, the server must send these headers, which GitHub Pages
cannot (Firebase Hosting and others can):

```
Cross-Origin-Opener-Policy: same-origin
Cross-Origin-Embedder-Policy: require-corp
```

Upload every file of the export, including `libfreestick.web.….wasm`, and
serve `.wasm` files as `application/wasm`. A Content Security Policy must
allow `'unsafe-eval'`, which Godot needs for any extension.

FreeStick reads controllers in two ways:

- **Gamepad API**, in every browser. The browser shows a controller only after
  the player presses a button on it, and gives processed values.
- **WebHID**, in Chrome and Edge on computers. The controller's own reports:
  raw values and every control. The player must allow the controller once:

```gdscript
func _ready() -> void:
	$AllowButton.visible = controllers.can_request_controller()

func _on_allow_button_pressed() -> void:
	controllers.request_controller()
```

Browsers show the list only in answer to a click or key press, so call it from
one. A controller found both ways is reported once. WebHID and vibration need
HTTPS or `localhost`. Use one `FreeStick` node at a time in a browser: a second
one takes the controllers over from the first.

### Android

Turn on the FreeStick plugin (Project > Project Settings > Plugins), install
the Android build template (Project > Install Android Build Template) and turn
on **Use Gradle Build** in the export preset. The plugin adds a small library
that passes controller input on to FreeStick; your game needs no Activity of
its own, and Godot still receives the same input. It asks for the `VIBRATE`
permission.

### iOS

The addon has an XCFramework, which Godot adds to the Xcode project. Xcode
signs it with your app. Godot's own export template (4.7) has no library for
the simulator of Apple silicon Macs, so test on a device.

### Computers

Exported macOS apps signed ad hoc need **Disable Library Validation**, as with
any extension. On Linux, HID controllers need read access to `/dev/hidraw*`
for full detail, which Steam's udev rules give; without it FreeStick uses
evdev. Never run a game as root for this. The Linux libraries need the C
library of Ubuntu 24.04 (glibc 2.39) or newer.

## Troubleshooting

- *"FreeStick could not start"*, or the `FreeStick` class is unknown: the
  library for this platform is missing from `addons/freestick/bin`.
- *Web: the class is unknown.* Extensions Support is off in the preset.
- *Web: no controller.* Press a button on it with the page in front.
- *Web: `unknown dylink.0 subsection` in the console.* Harmless: the addon was
  built with a newer Emscripten than Godot.
- *Android: "FreeStick finds no controllers".* The plugin or the Gradle build
  is off.

## Controllers FreeStick does not know

FreeStick has its own mappings, a community list of about a thousand more
controllers, and for the rest maps only what a controller's own description
makes clear ([how it works](https://github.com/AlanU/freestick#controllers-without-a-built-in-mapping)).
`get_controller(id).mapping_source` says which was used: treat
`MAPPING_COMMUNITY` and `MAPPING_AUTOMATIC` as unverified. Controls without a
mapping emit `unmapped_input`, and `get_elements()` names them ("Button 3").

Add your own with `add_button_mapping` and `add_range_mapping`, or load a newer
community list with `load_community_mappings(text)`; turn either fallback off
with `community_mappings` and `automatic_mappings` before the node enters the
tree. FreeStick never downloads anything itself.

## Versions

| FreeStick for Godot | C API | FreeStick core | Godot |
| --- | --- | --- | --- |
| 0.1.0 | 1.0 | 1.1.0 | 4.3 or later |

## Development

The addon is a GDExtension built with CMake (3.21 or later), a C++17 compiler
and Python 3. Configuring downloads Godot's C++ binding, godot-cpp, at a fixed
commit (`-DFREESTICK_GODOT_CPP_DIR=…` uses a copy you have instead).

```sh
# Both libraries for this computer, into project/addons/freestick/bin.
python3 bindings/godot/tool/package.py --build

# Tests: the test project (tests/) and its own library, with test
# controllers that stand in for real ones (Godot 4.3 or later).
cmake -S bindings/godot -B build/CMake/out/godot-tests -DCMAKE_BUILD_TYPE=Release \
    -DGODOTCPP_TARGET=template_debug -DFREESTICK_GODOT_TESTS=ON
cmake --build build/CMake/out/godot-tests
godot --headless --path bindings/godot/tests --import
godot --headless --path bindings/godot/tests --script test_freestick.gd

# The addon with the real backends: lists the controllers it finds.
godot --headless --path bindings/godot/project --import
godot --headless --path bindings/godot/project --script check.gd

# The libraries for other platforms, built on this computer: with Emscripten
# active; with ANDROID_HOME, an NDK and a JDK; on a Mac.
python3 bindings/godot/tool/package.py --build --platform web
python3 bindings/godot/tool/package.py --build --platform android
python3 bindings/godot/tool/package.py --build --platform ios

# A web export of the demo, in headless Chrome with simulated controllers.
godot --headless --path bindings/godot/project --export-release Web export/web/index.html
node bindings/godot/tests/web/test_web.mjs bindings/godot/project/export/web

# The addon ZIP file, in bindings/godot/dist (nothing is published). --check
# requires every platform: add libraries built on other computers with --from.
python3 bindings/godot/tool/package.py --build --zip
```

`project/` is also a small demo: open it in Godot and run it to see what your
controllers report. In a browser, serve the export over HTTP and open it on
`localhost`; opening the file does not work.

The web library is an Emscripten side module that contains FreeStick's browser
code and its own C++ library, so that one build works with Godot 4.3 and later
whichever Emscripten built Godot (4.3 and 4.7.2 are tested). The Android library
runs on Godot's render thread; `android/` has the plugin that brings input
there.

Licence: zlib, as FreeStick. The libraries include godot-cpp (MIT); the addon
carries its notice.
