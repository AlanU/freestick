# FreeStick C API

A C interface to FreeStick, for C programs and for languages that call C:
FFI (Dart, Python ctypes, Rust, …), P/Invoke, or JavaScript through the
WebAssembly module. The header is [include/freestick_c.h](include/freestick_c.h);
everything below is described there in more detail.

## What it offers

- Controller discovery and connection events. Each connection has its own
  number, so a controller that reconnects (and may get its old device ID
  back) is never confused with the one before it.
- Identification: controller API, vendor and product ID, names, and where each
  value comes from (the device, the platform, a mapping, or a stand-in value).
- Capabilities: element counts, each element's kind, range and HID usage, the
  named inputs it is mapped to, rumble support.
- Input events with FreeStick's named inputs and normalized values, and
  optionally raw element values before mapping.
- The current state of every named input (`freestick_get_input_states`),
  kept up to date even when events are lost.
- Mappings by vendor and product ID: add, remove, and ask where a mapping
  comes from.
- Mappings for controllers FreeStick does not know, from a community list or
  the controller's own description
  ([how it works](../../README.md#controllers-without-a-built-in-mapping)):
  `freestick_load_community_mappings` loads a newer list, and
  `freestick_options.disabled_fallbacks` turns either off.
- Names for unmapped controls, such as "Button 3" (`freestick_element_label`).
- Rumble: the default effect, weak and strong motors with a duration, stop.

## Building

The C API is part of FreeStick's CMake build (`build/CMake`) and is on by
default (`FREESTICK_BUILD_C_API`):

| Target | What it is |
| --- | --- |
| `FreeStick::C` | Static library `freestick_c_static`. Users get `FREESTICK_C_STATIC` defined. |
| `FreeStick::CShared` | Shared library `freestick_c` (`freestick_c.dll` with its import library on Windows). Exports only the `freestick_*` functions. |
| `FreeStickCWeb` | With Emscripten: `freestick_c.js` and `freestick_c.wasm`, a browser module (`createFreeStickModule`) that exports the C API and includes FreeStick's WebHID and Gamepad API backends. |

```cmake
add_subdirectory(path/to/freestick/build/CMake freestick)
target_link_libraries(my_app PRIVATE FreeStick::C)   # or FreeStick::CShared
```

FreeStick's release packages include the C API: the header at
`bindings/c/include/freestick_c.h`, the static library, and the shared
library where the platform uses one (macOS, Linux, Windows, Android), the
browser module in the web package, and `FreeStickC.xcframework` in the Apple
package.

## Using it

```c
#include "freestick_c.h"

freestick_context *context = NULL;
if (freestick_create(NULL, &context) != FREESTICK_OK) { /* see freestick_status_name */ }

/* Once per frame: */
freestick_event events[64];
uint32_t count = 0;
freestick_update(context);
freestick_read_events(context, events, 64, sizeof(freestick_event), &count);
for (uint32_t i = 0; i < count; ++i) {
    if (events[i].type == FREESTICK_EVENT_BUTTON_DOWN && events[i].input == FREESTICK_INPUT_A) { /* … */ }
}

freestick_destroy(context);
```

A console program without a loop of its own can call
`freestick_wait(context, timeout_ms, &count)` in place of `freestick_update`:
it waits until there are events to read. On Apple platforms it also runs the
main run loop, which delivers controller input.

[examples/minimal.c](examples/minimal.c) lists controllers as they connect
and prints button presses.

## Rules

- **Threading.** A context belongs to the thread that created it; calls from
  another thread return `FREESTICK_ERROR_WRONG_THREAD`. On Apple platforms and
  Android create it on the main thread, where the platform delivers controller
  input; on Apple platforms that thread's run loop must run, which user
  interface frameworks, game engines and `freestick_wait` do. There are no
  callbacks and no locks. `freestick_destroy_all` destroys every context the
  calling thread created and has not destroyed, for environments that restart
  an application's code inside a running process (a development hot restart).
- **Memory.** The caller provides every buffer; nothing returned points into
  FreeStick except the constant strings of `freestick_core_version` and
  `freestick_status_name` and the message of `freestick_last_error` (valid
  until the next call with that context). No C++ exception or type crosses the
  interface.
- **Errors.** Every function that can fail returns a `freestick_status`;
  `freestick_last_error` gives the message.
- **Events.** Events wait in a queue of `event_capacity` (1024 by default).
  When it is full, further events are counted and reported once by a
  `FREESTICK_EVENT_OVERFLOW` event with `lost_count`; `sequence` counts lost
  events too. After an overflow, re-read the controller list and
  `freestick_get_input_states`: each state's `sequence` is the event that
  last changed it, so skip queued events that are not later.
- **Time.** `observed_ns` is when FreeStick queued the event, on
  `freestick_now_ns()`'s monotonic clock. Where the platform says when it
  received the input, `source_time_ns` gives it on `source_clock`
  (`source_time` tells whether the platform reported the time or FreeStick
  polled it). Times on different clocks do not compare, so FreeStick does not
  report a latency.
- **Values.** Sticks are -1 (left, up) to 1. Triggers are 0 at rest to 1 fully
  pressed. Buttons are 0 when released and 1 when pressed; on Apple devices, a
  pressure-sensitive button reports how hard it is pressed, between 0 and 1.
  The C++ library's own values differ: there, triggers and buttons are -1 at
  rest on most platforms. Each stick learns its resting dead zone in the first
  second or so after it connects, and most backends report 0 for it until then.

## Versions and compatibility

`FREESTICK_C_VERSION` (the header) and `freestick_api_version()` (the library)
are `(major << 16) | (minor << 8) | patch`. Pass the header's version in
`freestick_options.api_version`; a library with another major version refuses
it with `FREESTICK_ERROR_VERSION_MISMATCH`. Within a major version:

- functions and enumeration values are only added; treat values you do not
  know as unknown;
- structs only grow at the end. Structs passed alone begin with
  `struct_size`, and arrays of structs take the size of one, so a library
  fills only the bytes your version of the struct has;
- the shared library's file name carries the major version
  (`libfreestick_c.so.1`, `libfreestick_c.1.dylib`).

The C API's version is independent of FreeStick's: see
[the compatibility table](../README.md).

## Tests

With `FREESTICK_BUILD_TESTS`, `ctest` runs the C API tests (`FreeStick.c_api`)
and checks that the header compiles as C (`FreeStick.c_header`). The tests
drive test controllers, so no hardware is needed. `FreeStickCTestHooks` is a
shared library with the C API and hooks that connect test controllers, for
testing language bindings; it is not installed or packaged.
