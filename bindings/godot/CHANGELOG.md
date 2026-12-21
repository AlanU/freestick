# Changelog

## 0.1.0 (unreleased)

- First version: the `FreeStick` node, with signals for connections and
  input, polling (`is_pressed`, `get_value`), controller and element
  descriptions, raw values, mappings, SDL's community controller list and
  vibration.
- macOS (universal), Windows (x86-64, ARM64) and Linux (x86-64, ARM64; hidraw
  and evdev).
- Web exports, through WebHID and the browser's Gamepad API, with and without
  thread support. `request_controller` shows the browser's list of
  controllers (`can_request_controller`, `controller_request_finished`).
- iOS (device and simulator libraries) and Android (an export plugin and a
  Godot Android plugin; no Activity of your own needed).
- Godot 4.3 or newer.
