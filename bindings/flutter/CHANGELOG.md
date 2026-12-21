## 0.1.0 (unreleased)

- First preview: controller discovery, identification, capabilities, input
  events, raw input, mappings and rumble on Android, iOS, macOS and the web,
  through the FreeStick C API 1.0. Windows build files are included but not
  yet tested. Linux (alpha): hidraw and evdev (`ControllerApi.hidRaw`,
  `ControllerApi.evdev`).
- Connection numbers on events and controller information, and the current
  state of every named input (`FreeStick.inputStates`).
- Mappings for controllers FreeStick does not know: a community list
  (SDL_GameControllerDB) and the controls that are clear from the controller's
  own description (`MappingSource.community` and `MappingSource.automatic`),
  `FreeStick.loadCommunityMappings` for a newer list, and
  `ElementInfo.label` ("Button 3") for unmapped controls.
- In debug builds, the first `FreeStick.open` after a hot restart closes the
  FreeStick instances the earlier run left open (C API `freestick_destroy_all`).
