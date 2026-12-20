// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).

import 'backend.dart';
import 'backend_factory.dart';
import 'models.dart';
import 'types.dart';

/// FreeStick: the game controllers connected to this device.
///
/// Open one with [FreeStick.open], call [update] regularly (once per frame
/// is typical) and read what happened with [readEvents]. Controllers and
/// their elements can be queried at any time. Close it with [close].
///
/// FreeStick runs on the thread that opened it, which must be the platform
/// thread on Apple platforms and Android (the root isolate in Flutter 3.35
/// and later, where the UI and platform threads are merged). Calls from
/// another isolate fail with [FreeStickException.wrongThread].
class FreeStick {
  FreeStick._(this._backend);

  /// Web only: where the FreeStick browser module (freestick_c.js, with
  /// freestick_c.wasm beside it) is loaded from. The default is the
  /// package's asset in a Flutter web app.
  static String webModuleUrl = 'assets/packages/freestick/web/freestick_c.js';

  final FreeStickBackend _backend;
  bool _closed = false;

  /// Whether [open] ran in this isolate (static fields start over on a hot
  /// restart).
  static bool _openedBefore = false;

  /// Opens FreeStick. [eventCapacity] events are kept between reads; when
  /// more arrive, the rest are counted and reported by [EventsLost].
  /// [rawInput] queues [RawInput] events from the start.
  ///
  /// Controllers that neither FreeStick nor the platform knows get a mapping
  /// from the community list ([communityMappings], see
  /// [loadCommunityMappings]) or else from their own description, for the
  /// controls it makes clear ([automaticMappings]); set either to false to
  /// leave them unmapped. [ControllerInfo.mappingSource] says which was used.
  ///
  /// On the web the FreeStick module is loaded first. Throws
  /// [FreeStickException] when FreeStick cannot start.
  ///
  /// In debug builds (assertions on), the first [open] after the program
  /// starts or hot restarts first closes the FreeStick instances that an
  /// earlier run left open on this thread, as a hot restart never calls
  /// [close].
  static Future<FreeStick> open(
      {int eventCapacity = 1024,
      bool rawInput = false,
      bool communityMappings = true,
      bool automaticMappings = true}) async {
    if (eventCapacity < 1) throw ArgumentError.value(eventCapacity, 'eventCapacity');
    var debug = false;
    assert(debug = true);
    if (debug && !_openedBefore) {
      final closed = await closeLeftoverContexts();
      if (closed > 0) {
        // ignore: avoid_print
        print('FreeStick: closed $closed instance${closed == 1 ? '' : 's'} left open by an earlier run (hot restart)');
      }
    }
    _openedBefore = true;
    final backend = await createFreeStickBackend(
        eventCapacity: eventCapacity,
        rawInput: rawInput,
        // freestick_fallback flags
        disabledFallbacks: (communityMappings ? 0 : 1) | (automaticMappings ? 0 : 2));
    final freestick = FreeStick._(backend);
    final host = FreeStickHost.current;
    if (host != null) {
      try {
        await host.attach();
      } catch (_) {
        backend.close();
        rethrow;
      }
    }
    return freestick;
  }

  /// The C API version of the loaded library: (major << 16) | (minor << 8) | patch.
  int get apiVersion => _backend.apiVersion;

  /// The FreeStick version of the loaded library, for example "1.1.0".
  String get coreVersion => _backend.coreVersion;

  /// The clock of [ControllerEvent.observedNanoseconds], in nanoseconds.
  int nowNanoseconds() => _backend.nowNanoseconds();

  /// Reads new input from backends that poll and queues events.
  void update() => _live.update();

  /// Removes and returns up to [maximum] queued events, oldest first.
  List<ControllerEvent> readEvents({int maximum = 256}) => _live.readEvents(maximum);

  /// Queue [RawInput] events (true) or stop (false). Off costs nothing.
  void setRawInput(bool enabled) => _live.setRawInput(enabled);

  /// The IDs of the connected controllers, ascending.
  List<int> get deviceIds => _live.deviceIds();

  /// What FreeStick knows about a controller; null when it is not connected.
  ControllerInfo? controller(int id) => _live.controller(id);

  /// The controller's elements, by ID; empty when it is not connected.
  List<ElementInfo> elements(int id) => _live.elements(id);

  /// The current state of each named input of a connected controller,
  /// ordered by input code: the inputs [ControllerInfo.inputs] lists and any
  /// other mapped input that has reported. Unmapped elements are not
  /// included. The states include events not read yet and events lost to
  /// an overflow, so after [EventsLost] read them again and skip queued
  /// events whose sequence is not later than the input's
  /// [InputState.sequence]. Empty when the controller is not connected.
  List<InputState> inputStates(int id) => _live.inputStates(id);

  /// Maps a two-state element (a button) of every controller with this
  /// vendor and product ID, replacing its current mapping. Applies to
  /// backends that use FreeStick's mapping tables (IOHID, WebHID,
  /// DirectInput).
  void addButtonMapping({
    required int vendorId,
    required int productId,
    required int elementId,
    required ControllerInput input,
  }) =>
      _live.addButtonMapping(vendorId, productId, elementId, input);

  /// Maps the values [minimum]..[maximum] of an element: an axis or trigger
  /// ([InputAction.changed]), or a hat position ([InputAction.pressed]).
  void addRangeMapping({
    required int vendorId,
    required int productId,
    required int elementId,
    required int minimum,
    required int maximum,
    required ControllerInput input,
    InputAction action = InputAction.changed,
  }) =>
      _live.addRangeMapping(vendorId, productId, elementId, minimum, maximum, input, action);

  /// Removes every mapping of a vendor and product ID, built-in ones included.
  void removeMappings({required int vendorId, required int productId}) =>
      _live.removeMappings(vendorId, productId);

  /// Where the mapping of a vendor and product ID comes from.
  MappingSource mappingSource({required int vendorId, required int productId}) =>
      _live.mappingSource(vendorId, productId);

  /// Uses another copy of the community list of controllers, such as a newer
  /// one the application downloaded, in place of the one bundled with
  /// FreeStick. [text] is the contents of `gamecontrollerdb.txt` from
  /// https://github.com/mdqinc/SDL_GameControllerDB. FreeStick does not
  /// download anything itself, and does not keep the list for the next run.
  /// Connected controllers follow straight away.
  ///
  /// Returns how many controllers the list has. Throws
  /// [FreeStickException] with [FreeStickException.invalidArgument], keeping
  /// the current list, when there is nothing in it FreeStick can use.
  int loadCommunityMappings(String text) => _live.loadCommunityMappings(text);

  /// Plays the controller's default rumble.
  void rumble(int id) => _live.rumble(id);

  /// Rumbles the weak (high-frequency) and strong (low-frequency) motors, 0
  /// to 1, for [duration] (see [ControllerInfo.vibration]). Throws
  /// [FreeStickException] with [FreeStickException.unsupported] when the
  /// controller cannot.
  void vibrate(int id, {required double weak, required double strong, required Duration duration}) =>
      _live.vibrate(id, weak, strong, duration.inMilliseconds);

  /// Stops a rumble, where [VibrationSupport.stop].
  void stopVibration(int id) => _live.stopVibration(id);

  /// In the browser, with WebHID (Chrome and Edge on desktop computers):
  /// whether [requestDevices] can ask for controllers. Controllers read
  /// through the Gamepad API need no request: they appear once one of their
  /// buttons is pressed.
  bool get canRequestDevices => _live.canRequestDevices;

  /// Shows the browser's WebHID chooser; call it from a user gesture (a
  /// button press). Returns how many controllers the user granted. Elsewhere
  /// returns 0.
  Future<int> requestDevices() => _live.requestDevices();

  bool get isClosed => _closed;

  /// Stops FreeStick. The object cannot be used afterwards.
  Future<void> close() async {
    if (_closed) return;
    _closed = true;
    final host = FreeStickHost.current;
    try {
      if (host != null) await host.detach();
    } finally {
      _backend.close();
    }
  }

  FreeStickBackend get _live {
    if (_closed) throw StateError('FreeStick is closed');
    return _backend;
  }
}

/// A FreeStick around [backend] (tests; not exported by the package).
FreeStick freeStickWithBackend(FreeStickBackend backend) => FreeStick._(backend);
