/**************************************************************************
   FreeStick Gamepad API glue (experimental; every browser with
   navigator.getGamepads).
   Created by Alan Uthoff on 12/13/2026. Copyright (C) 2026. zlib license.

   Linked into an Emscripten module with --post-js (the FreeStick CMake
   target adds it). It adds Module.freestickGamepad with:

     supported        true when the browser has navigator.getGamepads
     poll()           reads every gamepad and reports connections,
                      disconnections and changed values to the backend
                      (FSWebGamepadJoystickDeviceManager::update calls it)
     announceAll()    makes the next poll report every connected gamepad
                      again (the backend calls this when it is initialized)
     vibrate(handle, milliseconds, weak, strong)
                      rumbles a controller (vibrationActuator, where the
                      browser has it); 0 milliseconds stops it. weak and
                      strong are the motor strengths, 0 to 1 (1 if left out)
     parseId(id)      the vendor ID, product ID and name in a gamepad ID,
                      as the backend receives them (exposed for tests)

   Browsers show a controller to the page only after one of its buttons is
   pressed while the page is visible, and stop updating values while the
   page is hidden. Everything runs on the browser's main thread.
**************************************************************************/
(function () {
  var pads = typeof navigator !== 'undefined' && typeof navigator.getGamepads === 'function';
  var tracked = new Map(); // gamepad index -> { handle, id, timestamp, gone }
  var nextHandle = 1;

  // Chrome and Edge: "Wireless Controller (STANDARD GAMEPAD Vendor: 054c
  // Product: 09cc)". Firefox: "54c-9cc-Wireless Controller". Other browsers
  // may give only a name; then the IDs are unknown, never guessed.
  // xinput: the browser reads the controller through XInput on Windows
  // ("Xbox 360 Controller (XInput STANDARD GAMEPAD)" in Chrome and Edge,
  // "xinput" in Firefox). Browsers offer vibration for every such
  // controller, whether it has motors or not.
  function parseId(id) {
    var xinput = /xinput/i.test(id);
    var chrome = /Vendor:\s*([0-9a-f]{1,4})\s+Product:\s*([0-9a-f]{1,4})/i.exec(id);
    if (chrome) {
      return { identified: true, vendor: parseInt(chrome[1], 16), product: parseInt(chrome[2], 16),
               name: id.replace(/\s*\([^()]*\)\s*$/, '').trim(), xinput: xinput };
    }
    var firefox = /^([0-9a-f]{1,4})-([0-9a-f]{1,4})-(.*)$/i.exec(id);
    if (firefox) {
      return { identified: true, vendor: parseInt(firefox[1], 16), product: parseInt(firefox[2], 16),
               name: firefox[3].trim(), xinput: xinput };
    }
    var name = id.replace(/\s*\([^()]*\)\s*$/, '').trim();
    // XInput: say so, as the browser's name is the same for every such
    // controller ("Xbox 360 Controller"), or only "xinput" in Firefox.
    if (xinput) name = /^xinput$/i.test(name) || !name ? 'XInput Controller' : name + ' (XInput)';
    return { identified: false, vendor: 0, product: 0, name: name, xinput: xinput };
  }

  function announce(pad, handle) {
    var info = parseId(pad.id || '');
    var name = new TextEncoder().encode(info.name + '\0');
    var pointer = _freestick_gamepad_buffer(name.length);
    if (!pointer) return false; // No backend yet.
    HEAPU8.set(name, pointer);
    _freestick_gamepad_connected(handle, info.identified ? 1 : 0, info.vendor, info.product, pointer,
                                 pad.mapping === 'standard' ? 1 : 0, pad.buttons.length,
                                 pad.axes.length, pad.vibrationActuator ? 1 : 0, info.xinput ? 1 : 0);
    return true;
  }

  function sendState(pad, handle) {
    var buttons = pad.buttons.length, axes = pad.axes.length;
    var pointer = _freestick_gamepad_buffer((buttons * 2 + axes) * 4);
    if (!pointer) return;
    var base = pointer >> 2;
    for (var index = 0; index < buttons; index++) {
      var button = pad.buttons[index];
      HEAPF32[base + index * 2] = button.value;
      HEAPF32[base + index * 2 + 1] = button.pressed ? 1 : 0;
    }
    for (var axis = 0; axis < axes; axis++) HEAPF32[base + buttons * 2 + axis] = pad.axes[axis];
    _freestick_gamepad_state(handle, pointer, buttons, axes, pad.timestamp || 0);
  }

  function poll() {
    if (!pads) return;
    var list = navigator.getGamepads() || [];
    tracked.forEach(function (entry, index) {
      var pad = list[index];
      if (entry.gone || !pad || !pad.connected || pad.id !== entry.id) {
        tracked.delete(index);
        _freestick_gamepad_disconnected(entry.handle);
      }
    });
    var hidden = typeof document !== 'undefined' && document.hidden;
    for (var index = 0; index < list.length; index++) {
      var pad = list[index];
      if (!pad || !pad.connected) continue;
      var entry = tracked.get(index);
      if (!entry) {
        entry = { handle: nextHandle++, id: pad.id, timestamp: -1, gone: false };
        if (!announce(pad, entry.handle)) return;
        tracked.set(index, entry);
      }
      if (hidden) continue; // The browser stops updating hidden pages.
      // An unchanged timestamp means no new data; some browsers leave it 0.
      if (pad.timestamp && pad.timestamp === entry.timestamp) continue;
      entry.timestamp = pad.timestamp;
      sendState(pad, entry.handle);
    }
  }

  // A controller unplugged and replugged between two polls keeps its slot;
  // the event makes the next poll report it as a new connection.
  if (pads && typeof addEventListener === 'function') {
    addEventListener('gamepaddisconnected', function (event) {
      var entry = tracked.get(event.gamepad.index);
      if (entry) entry.gone = true;
    });
  }

  function padFor(handle) {
    var found = null;
    tracked.forEach(function (entry, index) { if (entry.handle === handle) found = index; });
    if (found === null) return null;
    var list = navigator.getGamepads() || [];
    return list[found] || null;
  }

  Module['freestickGamepad'] = {
    'supported': pads,
    'poll': poll,
    'announceAll': function () { tracked.clear(); },
    'parseId': parseId,
    'vibrate': function (handle, milliseconds, weak, strong) {
      var pad = padFor(handle);
      var actuator = pad && pad.vibrationActuator;
      if (!actuator) {
        console.warn('FreeStick: this browser cannot vibrate the controller.');
        return;
      }
      var played = milliseconds > 0
          ? actuator.playEffect('dual-rumble', { startDelay: 0, duration: milliseconds,
                                                 weakMagnitude: weak === undefined ? 1.0 : weak,
                                                 strongMagnitude: strong === undefined ? 1.0 : strong })
          : actuator.reset();
      Promise.resolve(played).catch(function (error) {
        console.warn('FreeStick: rumble failed: ' + error);
      });
    },
  };
})();
