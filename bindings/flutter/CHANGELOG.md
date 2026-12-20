## 0.1.0 (unreleased)

- First preview: controller discovery, identification, capabilities, input
  events, raw input, mappings and rumble on Android, iOS, macOS and the web,
  through the FreeStick C API 1.0. Windows build files are included but not
  yet tested.
- Connection numbers on events and controller information, and the current
  state of every named input (`FreeStick.inputStates`).
- In debug builds, the first `FreeStick.open` after a hot restart closes the
  FreeStick instances the earlier run left open (C API `freestick_destroy_all`).
