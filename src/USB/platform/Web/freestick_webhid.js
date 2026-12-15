/**************************************************************************
   FreeStick WebHID glue (experimental; Chrome and Edge).
   Created by Alan Uthoff on 12/13/2026. Copyright (C) 2026. zlib license.

   Linked into an Emscripten module with --post-js (the FreeStick CMake
   target adds it), so it runs inside the module and calls the WebHID
   backend's exported C functions directly. It adds
   Module.freestickWebHID with:

     supported        true when the browser has navigator.hid
     start()          opens game controllers the user granted before and
                      follows connect/disconnect; resolves to supported
     requestDevice()  shows the browser's chooser (call from a click);
                      resolves to the number of controllers chosen
     announceAll()    sends every open controller to the backend again
                      (the backend calls this when it is initialized)
     vibrate(handle, milliseconds, weak, strong)
                      rumbles a controller through the Gamepad API
                      (vibrationActuator); 0 milliseconds stops it. weak and
                      strong are the motor strengths, 0 to 1 (1 if left out)

   Everything runs on the browser's main thread.
**************************************************************************/
(function () {
  var GAME_CONTROLLERS = [
    { usagePage: 0x01, usage: 0x04 }, // Joystick
    { usagePage: 0x01, usage: 0x05 }, // Game Pad
    { usagePage: 0x01, usage: 0x08 }, // Multi-axis Controller
  ];
  var hid = typeof navigator !== 'undefined' && navigator.hid ? navigator.hid : null;
  var handles = new Map(); // HIDDevice -> handle
  var nextHandle = 1;
  var started = false;

  function isGameController(device) {
    return device.collections.some(function (collection) {
      return GAME_CONTROLLERS.some(function (filter) {
        return filter.usagePage === collection.usagePage && filter.usage === collection.usage;
      });
    });
  }

  function hex4(value) {
    return ('000' + value.toString(16)).slice(-4);
  }

  // The same controller in the Gamepad API, matched by vendor and product
  // ID (Chrome's gamepad IDs end with "Vendor: 054c Product: 0ce6)"). The
  // browser lists a controller only after one of its buttons is pressed.
  // Two identical controllers cannot be told apart; the first one is used.
  function gamepadFor(device) {
    if (typeof navigator === 'undefined' || !navigator.getGamepads) return null;
    var tag = 'vendor: ' + hex4(device.vendorId) + ' product: ' + hex4(device.productId);
    var pads = navigator.getGamepads();
    for (var index = 0; index < pads.length; index++) {
      if (pads[index] && pads[index].id.toLowerCase().indexOf(tag) >= 0) return pads[index];
    }
    return null;
  }

  // Whether the browser can rumble the controller: only when it lists the
  // same controller as a gamepad with a vibration actuator. Output reports
  // do not mean rumble (they also drive LEDs and modes), so nothing is
  // assumed when the gamepad is not listed.
  function canVibrate(device) {
    var pad = gamepadFor(device);
    return !!(pad && pad.vibrationActuator);
  }

  // The logical range of a variable field. Chrome on Windows builds report
  // items from the Windows HID parser, not from the descriptor: button ranges
  // arrive as 0..0, and a maximum with its top bit set (65535 in 16 bits)
  // arrives sign-extended (-1). Neither is possible for a field that changes,
  // so such a range is rebuilt from the field's size. Valid ranges, as Chrome
  // reports them on macOS and Linux, are unchanged.
  function logicalRange(item) {
    var minimum = item.logicalMinimum, maximum = item.logicalMaximum, size = item.reportSize;
    if (item.isConstant || item.isArray || !(size > 0 && size < 32)) return [minimum, maximum];
    var top = Math.pow(2, size) - 1;
    if (minimum >= 0 && maximum < 0) {
      var unsigned = maximum + Math.pow(2, size);
      if (unsigned >= minimum && unsigned <= top) maximum = unsigned;
    }
    if (minimum === 0 && maximum === 0) maximum = top;
    return [minimum, maximum];
  }

  function onWindows() {
    if (typeof navigator === 'undefined') return false;
    if (navigator.userAgentData && navigator.userAgentData.platform)
      return navigator.userAgentData.platform === 'Windows';
    return /Windows/.test(navigator.userAgent || '');
  }

  // Whether the browser shows Windows' HID view of an XInput controller
  // rather than the controller's own reports: on Windows, a Game Pad whose
  // input has X, Y, Rx and Ry, a single Z (both triggers share it) and no
  // Rz, a hat, and buttons from Button 1. Windows builds the same view for
  // every XInput controller; FreeStick's HID mappings do not describe it.
  function hasXInputLayout(device) {
    if (!onWindows()) return false;
    return device.collections.some(function (collection) {
      if (collection.usagePage !== 0x01 || collection.usage !== 0x05) return false;
      var usages = {}, buttonsFromOne = false;
      (collection.inputReports || []).forEach(function (report) {
        report.items.forEach(function (item) {
          if (item.isConstant) return;
          (item.usages || []).forEach(function (usage) { usages[usage] = true; });
          if (item.isRange && item.usageMinimum === 0x90001) buttonsFromOne = true;
        });
      });
      return buttonsFromOne && usages[0x10039] &&
             usages[0x10030] && usages[0x10031] && usages[0x10033] && usages[0x10034] &&
             usages[0x10032] && !usages[0x10035];
    });
  }

  // The input report items, in descriptor order, as the words the backend
  // expects (see FSWebHIDJoystickDeviceManager::deviceAdded).
  function itemWords(device) {
    var words = [];
    function addReport(report) {
      report.items.forEach(function (item) {
        var usages = item.usages || [];
        var flags = (item.isConstant ? 1 : 0) | (item.isArray ? 2 : 0) | (item.isRange ? 4 : 0);
        var range = logicalRange(item);
        words.push(report.reportId, flags, item.reportSize, item.reportCount,
                   range[0], range[1],
                   item.usageMinimum || 0, item.usageMaximum || 0, usages.length);
        usages.forEach(function (usage) { words.push(usage); });
      });
    }
    // Only top-level collections: the browser also lists each nested
    // collection's items in every parent collection's reports, in
    // descriptor order, so reading the children too would count them twice.
    device.collections.forEach(function (collection) {
      (collection.inputReports || []).forEach(addReport);
    });
    return Int32Array.from(words);
  }

  function announce(device, handle) {
    if (!device.opened) return;
    var words = itemWords(device);
    var name = new TextEncoder().encode((device.productName || '') + '\0');
    var nameBytes = (name.length + 3) & ~3;
    var pointer = _freestick_webhid_buffer(nameBytes + words.length * 4);
    if (!pointer) return; // No backend yet; init() calls announceAll().
    HEAPU8.set(name, pointer);
    HEAP32.set(words, (pointer + nameBytes) >> 2);
    _freestick_webhid_device_added(handle, device.vendorId, device.productId,
                                   pointer, pointer + nameBytes, words.length,
                                   canVibrate(device) ? 1 : 0, hasXInputLayout(device) ? 1 : 0);
  }

  function onInputReport(event) {
    var handle = handles.get(event.device);
    if (!handle) return;
    var data = event.data;
    var pointer = _freestick_webhid_buffer(data.byteLength);
    if (!pointer) return;
    HEAPU8.set(new Uint8Array(data.buffer, data.byteOffset, data.byteLength), pointer);
    _freestick_webhid_input_report(handle, event.reportId, pointer, data.byteLength, event.timeStamp || 0);
  }

  async function open(device) {
    if (!isGameController(device) || handles.has(device)) return;
    try {
      if (!device.opened) await device.open();
    } catch (error) {
      console.warn('FreeStick: could not open ' + device.productName + ': ' + error);
      return;
    }
    var handle = nextHandle++;
    handles.set(device, handle);
    device.addEventListener('inputreport', onInputReport);
    announce(device, handle);
  }

  function close(device) {
    var handle = handles.get(device);
    if (!handle) return;
    handles.delete(device);
    device.removeEventListener('inputreport', onInputReport);
    _freestick_webhid_device_removed(handle);
  }

  Module['freestickWebHID'] = {
    'supported': !!hid,
    'start': async function () {
      if (!hid) return false;
      if (!started) {
        started = true;
        hid.addEventListener('connect', function (event) { open(event.device); });
        hid.addEventListener('disconnect', function (event) { close(event.device); });
      }
      var granted = await hid.getDevices();
      for (var index = 0; index < granted.length; index++) await open(granted[index]);
      return true;
    },
    'requestDevice': async function () {
      if (!hid) return 0;
      var chosen = await hid.requestDevice({ filters: GAME_CONTROLLERS });
      for (var index = 0; index < chosen.length; index++) await open(chosen[index]);
      return chosen.length;
    },
    'announceAll': function () {
      handles.forEach(function (handle, device) { announce(device, handle); });
    },
    'vibrate': function (handle, milliseconds, weak, strong) {
      var device = null;
      handles.forEach(function (value, key) { if (value === handle) device = key; });
      if (!device) return;
      var pad = gamepadFor(device);
      if (!pad) {
        console.warn('FreeStick: press a button on ' + device.productName +
                     ' first; the browser shows a controller to the page only after that.');
        return;
      }
      var actuator = pad.vibrationActuator;
      if (!actuator) {
        console.warn('FreeStick: this browser cannot vibrate ' + device.productName + '.');
        return;
      }
      var played = milliseconds > 0
          ? actuator.playEffect('dual-rumble', { startDelay: 0, duration: milliseconds,
                                                 weakMagnitude: weak === undefined ? 1.0 : weak,
                                                 strongMagnitude: strong === undefined ? 1.0 : strong })
          : actuator.reset();
      Promise.resolve(played).catch(function (error) {
        console.warn('FreeStick: rumble failed on ' + device.productName + ': ' + error);
      });
    },
  };
})();
