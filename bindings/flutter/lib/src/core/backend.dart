// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).

import 'models.dart';
import 'types.dart';

/// One open FreeStick context, on native platforms through FFI and in the
/// browser through the WebAssembly module. Calls map one to one onto the C
/// API (bindings/c/include/freestick_c.h).
abstract interface class FreeStickBackend {
  int get apiVersion;
  String get coreVersion;
  int nowNanoseconds();
  void update();
  List<ControllerEvent> readEvents(int maximum);
  void setRawInput(bool enabled);
  List<int> deviceIds();
  ControllerInfo? controller(int id);
  List<ElementInfo> elements(int id);

  /// Empty when the controller is not connected.
  List<InputState> inputStates(int id);
  void addButtonMapping(int vendorId, int productId, int elementId, ControllerInput input);
  void addRangeMapping(int vendorId, int productId, int elementId, int minimum, int maximum,
      ControllerInput input, InputAction action);
  void removeMappings(int vendorId, int productId);
  MappingSource mappingSource(int vendorId, int productId);
  int loadCommunityMappings(String text);
  void rumble(int id);
  void vibrate(int id, double weak, double strong, int durationMilliseconds);
  void stopVibration(int id);

  /// Whether [requestDevices] can grant access to more controllers (WebHID).
  bool get canRequestDevices;
  Future<int> requestDevices();
  void close();
}

/// Platform work around opening and closing FreeStick, registered by the
/// Flutter plugin (forwarding Android input, for example). Pure Dart use
/// needs none.
abstract class FreeStickHost {
  static FreeStickHost? current;

  /// Called after the context is created, on the same thread.
  Future<void> attach();

  /// Called before the context is closed.
  Future<void> detach();
}
