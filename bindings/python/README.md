# FreeStick for Python

Game controllers and joysticks for Python programs, through the
[FreeStick](https://github.com/AlanU/freestick) C++ library. FreeStick maps
each controller to named inputs (A, B, the D-pad, sticks, triggers, …) with
normalized values, and reports what it knows about the controller and where
that information comes from.

> Preview (0.1.0). The API may change before 1.0.

```python
from freestick import ControllerInput, FreeStick, InputChanged

with FreeStick() as freestick:
    while True:
        freestick.wait()
        for event in freestick.read_events():
            if isinstance(event, InputChanged) and event.is_press:
                print(event.device_id, event.input.name)
                if event.input is ControllerInput.START:
                    raise SystemExit
```

## Platforms

| Platform | Controllers through | Notes |
| --- | --- | --- |
| macOS 12 or later (Apple silicon and Intel) | IOHID and GameController | Use FreeStick from the main thread. |
| Windows | XInput and DirectInput | Not yet tested with controllers from Python. |
| Linux (x86-64 and ARM64) | None yet | The package builds, loads and runs, but **finds no controllers**: FreeStick's Linux backend is not finished. |

Python 3.11 or later. The package has no dependencies.

## Installing

Not on PyPI yet. From a copy of the FreeStick repository, with CMake and a
C++ compiler:

```sh
python bindings/python/tool/prepare_package.py
pip install ./bindings/python
```

## Using it

**Your program has a loop** (a game, a window): call `update()` once per
frame, then `read_events()`.

**It does not** (a script): call `wait()`, which returns when there are events
to read, or after the timeout you give it. On macOS controller input arrives
through the main run loop, which `wait()` runs for you.

```python
freestick.device_ids                 # connected controllers
info = freestick.controller(id)      # name, IDs, API, inputs, mapping source, rumble …
freestick.elements(id)               # every button, axis and hat, with range and HID usage
freestick.input_states(id)           # the current state of each named input
freestick.vibrate(id, weak=0.3, strong=0.8, duration=0.5)
```

Events are data classes, so `match` works well on them:
`ControllerConnected`, `ControllerDisconnected`, `InputChanged`, `RawInput`
(after `set_raw_input(True)`) and `EventsLost`.
[examples/monitor.py](examples/monitor.py) shows them all.

**Values.** Buttons are 1 when pressed; a released button's value depends on
the backend, so use `is_press` and `is_release`. Sticks are -1 to 1. Triggers
are 1 when fully pressed and -1 or 0 at rest, depending on the backend.

**Identity.** A device ID can be given to another controller after the first
disconnects; `connection` is never reused.

**Threads.** A `FreeStick` belongs to the thread that opened it (the main
thread on macOS). `wait()` lets other Python threads run meanwhile.

**Errors.** Failures raise `FreeStickError`, whose `status` says why. Asking
about a controller that has disconnected is not an error: `controller()`
returns `None`, and `elements()` and `input_states()` are empty.

## Controllers FreeStick does not know

FreeStick has its own mappings, a community list of about a thousand more
controllers, and for the rest maps only what a controller's own description
makes clear ([how it works](https://github.com/AlanU/freestick#controllers-without-a-built-in-mapping)).
`ControllerInfo.mapping_source` says which was used: treat `COMMUNITY` and
`AUTOMATIC` as unverified. Controls without a mapping arrive as `InputChanged`
with `mapped=False`, and `ElementInfo.label` names them ("Button 3").

Add your own with `add_button_mapping` and `add_range_mapping`, or load a newer
community list with `load_community_mappings(text)`. FreeStick never downloads
anything itself.

## Versions

| FreeStick for Python | C API | FreeStick core | Python |
| --- | --- | --- | --- |
| 0.1.0 | 1.0 | 1.0.0 with the 1.1 changes (unreleased) | 3.11 or later |

## Development

```sh
# Tests: with the C API's test library, which stands in for controllers.
cmake -S build/CMake -B build/CMake/out/dev -DFREESTICK_BUILD_TESTS=ON
cmake --build build/CMake/out/dev --target FreeStickCTestHooks
cd bindings/python
FREESTICK_C_TEST_LIBRARY=../../build/CMake/out/dev/bindings-c/libfreestick_c_test_hooks.dylib \
    PYTHONPATH=src python -m unittest discover -s tests

# Packages (nothing is published).
python tool/prepare_package.py
python -m build
```

`FREESTICK_C_LIBRARY` makes the package load another build of the C API
library. Licence: zlib, as FreeStick.
