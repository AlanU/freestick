# FreeStick for .NET

Game controllers and joysticks for .NET programs, through the
[FreeStick](https://github.com/AlanU/freestick) C++ library. FreeStick maps
each controller to named inputs (A, B, the D-pad, sticks, triggers, …) with
normalized values, and reports what it knows about the controller and where
that information comes from.

> Preview (0.1.0). The API may change before 1.0.

```csharp
using FreeStick;

using var freestick = new FreeStickContext();
var events = new ControllerEvent[64];
while (true)
{
    freestick.Wait(Timeout.InfiniteTimeSpan);
    var count = freestick.ReadEvents(events);
    foreach (var e in events.AsSpan(0, count))
    {
        if (e.IsPress) Console.WriteLine($"{e.DeviceId}: {e.Input}");
        if (e.IsPress && e.Input == ControllerInput.Start) return;
    }
}
```

## Platforms

| Platform | Controllers through | Notes |
| --- | --- | --- |
| macOS 12 or later (Apple silicon and Intel) | IOHID and GameController | Use FreeStick from the main thread. |
| Windows (x64, x86, ARM64) | XInput and DirectInput | Not yet tested with controllers from .NET. |
| Linux (x64 and ARM64) | None yet | The package loads and runs, but **finds no controllers**: FreeStick's Linux backend is not finished. |

.NET 8 or later. The package has no dependencies and works with trimming and
native AOT. Unity and Godot are not supported through this package.

## Installing

Not on NuGet yet. From a copy of the FreeStick repository, with CMake and a
C++ compiler, this makes a package for the computer it runs on:

```sh
python bindings/dotnet/tool/prepare_package.py --build
dotnet pack bindings/dotnet/src/FreeStick --output packages
dotnet add package FreeStick --source packages   # in your project
```

## Using it

**Your program has a loop** (a game, a window): call `Update()` once per
frame, then `ReadEvents`. Reading into your own buffer allocates nothing.

**It does not** (a console program): call `Wait`, which returns when there are
events to read, or after the timeout you give it. On macOS controller input
arrives through the main run loop, which `Wait` runs for you.

```csharp
freestick.DeviceIds                  // connected controllers
freestick.GetController(id)          // name, IDs, API, inputs, mapping source, rumble …
freestick.GetElements(id)            // every button, axis and hat, with range and HID usage
freestick.GetInputStates(id)         // the current state of each named input
freestick.Vibrate(id, weak: 0.3f, strong: 0.8f, TimeSpan.FromSeconds(0.5));
```

`ControllerEvent.Kind` says what happened: `Connected`, `Disconnected`,
`InputChanged`, `RawInput` (after `RawInput = true`) or `EventsLost`.
[examples/Monitor](https://github.com/AlanU/freestick/tree/master/bindings/dotnet/examples/Monitor)
shows them all.

**Values.** Buttons are 1 when pressed; a released button's value depends on
the backend, so use `IsPress` and `IsRelease`. Sticks are -1 to 1. Triggers are
1 when fully pressed and -1 or 0 at rest, depending on the backend.

**Identity.** A device ID can be given to another controller after the first
disconnects; `Connection` is never reused.

**Threads.** A context belongs to the thread that created it (the main thread
on macOS), and must be disposed there. In a console program, code after an
`await` runs on another thread: keep FreeStick's calls before it, or do not use
`await` in that method.

**Errors.** Failures throw `FreeStickException`, whose `Status` says why. Asking
about a controller that has disconnected is not an error: `GetController`
returns null, and `GetElements` and `GetInputStates` are empty.

## Controllers FreeStick does not know

FreeStick has its own mappings, a community list of about a thousand more
controllers, and for the rest maps only what a controller's own description
makes clear ([how it works](https://github.com/AlanU/freestick#controllers-without-a-built-in-mapping)).
`ControllerInfo.MappingSource` says which was used: treat `Community` and
`Automatic` as unverified. Controls without a mapping arrive as `InputChanged`
with `IsMapped` false, and `ElementInfo.Label` names them ("Button 3").

Add your own with `AddButtonMapping` and `AddRangeMapping`, or load a newer
community list with `LoadCommunityMappings(text)`. FreeStick never downloads
anything itself.

## Versions

| FreeStick for .NET | C API | FreeStick core | .NET |
| --- | --- | --- | --- |
| 0.1.0 | 1.0 | 1.0.0 with the 1.1 changes (unreleased) | 8 or later |

## Development

```sh
# Tests: with the C API's test library, which stands in for controllers.
cmake -S build/CMake -B build/CMake/out/dev -DFREESTICK_BUILD_TESTS=ON
cmake --build build/CMake/out/dev --target FreeStickCTestHooks
export FREESTICK_C_LIBRARY=$PWD/build/CMake/out/dev/bindings-c/libfreestick_c_test_hooks.dylib
dotnet test bindings/dotnet/tests/FreeStick.Tests
```

`FREESTICK_C_LIBRARY` makes the package load another build of the C API
library; the example needs it when run from the repository. Licence: zlib, as
FreeStick.
