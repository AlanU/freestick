# Extension example

`FSInputSummaryExtension` is a small FreeStick extension. While it is added to a device manager it:

- prints what FreeStick knows about each controller that connects (`getDeviceCapabilities`): its controller API, IDs, element counts, mapping source and rumble support;
- counts the raw values (`IFSRawInputListener`) and mapped inputs (`IFSJoystickListener`) each controller reports, and prints the counts when the controller disconnects.

It follows the pattern every extension uses: register listeners in `attach()`, remove them in `detach()`, and do no allocation or output while input arrives.

```cpp
FreeStickDeviceManager manager;
freestick::FSInputSummaryExtension summary(std::cout);
manager.init();
manager.addExtension(summary);
// ... call manager.update() regularly ...
manager.removeExtension(summary);
```

`main.cpp` runs the platform's device manager with the extension for a number of seconds. Desktop CMake builds build it as `ExtensionExample`:

```sh
cmake -S build/CMake -B build/CMake/out/desktop-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/CMake/out/desktop-debug --parallel
build/CMake/out/desktop-debug/ExtensionExample 30
```
