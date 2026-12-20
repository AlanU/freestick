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

| Platform | Controllers through | Notes |
| --- | --- | --- |
| macOS 12 or later (Apple silicon and Intel) | IOHID and GameController | |
| Windows (x86-64 and ARM64) | XInput and DirectInput | Not yet tested with controllers in Godot. |
| Linux (x86-64 and ARM64) | None yet | The addon builds, loads and runs, but **finds no controllers**: FreeStick's Linux backend is not finished. |
| Android, iOS, web | — | Not supported by the addon yet. |

Godot 4.3 or later.

## Installing

Not in the Asset Library yet. Build the addon (see Development), then copy
`project/addons/freestick` into your project's `addons/` folder, or unpack the
ZIP file `tool/package.py --zip` writes into your project.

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

**Values.** Buttons are 1 when pressed. Sticks are -1 to 1. Triggers are 1
when fully pressed and -1 or 0 at rest, depending on the platform.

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
| 0.1.0 | 1.0 | 1.0.0 with the 1.1 changes (unreleased) | 4.3 or later |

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

# The addon ZIP file, in bindings/godot/dist (nothing is published). --check
# requires every platform: add libraries built on other computers with --from.
python3 bindings/godot/tool/package.py --build --zip
```

`project/` is also a small demo: open it in Godot and run it to see what your
controllers report.

Licence: zlib, as FreeStick. The libraries include godot-cpp (MIT); the addon
carries its notice.
