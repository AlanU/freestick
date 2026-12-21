# Changelog

## 0.1.0 (unreleased)

- First version: the `FreeStick` node, with signals for connections and
  input, polling (`is_pressed`, `get_value`), controller and element
  descriptions, raw values, mappings, SDL's community controller list and
  vibration.
- macOS (universal) and Windows (x86-64, ARM64). Linux (x86-64, ARM64, alpha):
  hidraw and evdev, with `API_HIDRAW` and `API_EVDEV`.
- Godot 4.3 or newer.
