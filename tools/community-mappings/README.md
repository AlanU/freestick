# Community mappings

`src/USB/common/FSCommunityMappingData.cpp` is FreeStick's copy of
[SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB), a
community list of controller mappings, filtered and converted. `generate.cpp`
writes it, with the same code (`src/USB/common/FSCommunityMappings.cpp`)
that reads a list at run time.

To update it, from the repository root:

```sh
curl -fLO https://raw.githubusercontent.com/mdqinc/SDL_GameControllerDB/master/gamecontrollerdb.txt
cmake -S build/CMake -B build/CMake/out/tools -DFREESTICK_BUILD_TOOLS=ON
cmake --build build/CMake/out/tools --target GenerateCommunityMappings
build/CMake/out/tools/GenerateCommunityMappings gamecontrollerdb.txt REVISION \
    src/USB/common/FSCommunityMappingData.cpp
```

`REVISION` is the commit of SDL_GameControllerDB the text came from. Run the
tests afterwards, and do not commit `gamecontrollerdb.txt`.

## What is kept

The list names a controller's buttons and axes by number, counting them in an
order that differs by platform. On macOS it is the order of their HID usages,
which FreeStick can reproduce for any HID controller, so:

- macOS entries are used alone where a controller has one;
- otherwise Linux and Windows entries are used together. Windows numbers axes
  differently, so the right stick and analog triggers are never taken from
  Windows entries;
- a control that entries for the same vendor and product ID disagree about is
  left out, as are incomplete sticks and D-pads;
- entries that use another order are skipped: GameController's on macOS,
  adapters whose ports macOS counts together, and Linux drivers that
  rearrange buttons;
- entries for controllers without a USB vendor ID, and for Android and iOS,
  are skipped.

The list is not used yet with DirectInput on Windows. With WebHID, controllers
known only from Windows entries are left to the browser's own gamepad, which
is more complete.

## Licence

SDL_GameControllerDB is under the zlib licence, copyright Sam Lantinga. The
generated file keeps that notice and says that it is an altered version.
