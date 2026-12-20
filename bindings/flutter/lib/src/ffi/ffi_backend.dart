// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).

import 'dart:convert';
import 'dart:ffi';
import 'dart:io';

import 'package:ffi/ffi.dart';

import '../core/backend.dart';
import '../core/convert.dart';
import '../core/models.dart';
import '../core/types.dart';
import 'bindings.dart';

/// The C API version these bindings were written for.
const int bindingsApiVersion = 0x010000;

/// The library's file, by platform. The FREESTICK_C_LIBRARY environment
/// variable overrides it (for tests against a separately built library).
DynamicLibrary openFreeStickLibrary() {
  final override = Platform.environment['FREESTICK_C_LIBRARY'];
  if (override != null && override.isNotEmpty) return DynamicLibrary.open(override);
  if (Platform.isAndroid || Platform.isLinux) return DynamicLibrary.open('libfreestick_c.so');
  if (Platform.isWindows) return DynamicLibrary.open('freestick_c.dll');
  if (Platform.isIOS || Platform.isMacOS) {
    // CocoaPods builds the plugin, and the C API in it, as freestick.framework.
    try {
      return DynamicLibrary.open('freestick.framework/freestick');
    } on ArgumentError {
      return DynamicLibrary.process();
    }
  }
  throw const FreeStickException(FreeStickException.unavailable, 'FreeStick is not available on this platform');
}

FreestickFunctions? _functions;

FreestickFunctions loadFreeStickFunctions() {
  try {
    return _functions ??= FreestickFunctions(openFreeStickLibrary());
  } on FreeStickException {
    rethrow;
  } on Object catch (error) {
    throw FreeStickException(FreeStickException.unavailable, 'The FreeStick library could not be loaded: $error');
  }
}

Future<int> closeLeftoverContexts() async {
  try {
    return loadFreeStickFunctions().destroyAll();
  } on FreeStickException {
    return 0; // opening FreeStick reports it
  }
}

Future<FreeStickBackend> createFreeStickBackend(
        {required int eventCapacity, required bool rawInput, required int disabledFallbacks}) async =>
    FfiBackend.create(loadFreeStickFunctions(),
        eventCapacity: eventCapacity, rawInput: rawInput, disabledFallbacks: disabledFallbacks);

/// A FreeStick context through FFI. Buffers are allocated once and reused.
class FfiBackend implements FreeStickBackend {
  FfiBackend._(this._c, this._context);

  /// [create] is the C function that makes the context (freestick_create, or
  /// a test library's equivalent with the same signature).
  static FfiBackend create(FreestickFunctions c,
      {required int eventCapacity,
      required bool rawInput,
      int disabledFallbacks = 0,
      int Function(Pointer<FreestickOptions>, Pointer<Pointer<Void>>)? create}) {
    if (c.apiVersion() >> 16 != bindingsApiVersion >> 16) {
      throw FreeStickException(FreeStickException.versionMismatch,
          'The FreeStick library has C API ${_version(c.apiVersion())}; this package needs ${_version(bindingsApiVersion)}');
    }
    final options = calloc<FreestickOptions>();
    final out = calloc<Pointer<Void>>();
    try {
      options.ref
        ..structSize = sizeOf<FreestickOptions>()
        ..apiVersion = bindingsApiVersion
        ..eventCapacity = eventCapacity
        ..rawInput = rawInput ? 1 : 0
        ..disabledFallbacks = disabledFallbacks;
      final status = (create ?? c.create)(options, out);
      if (status != 0) {
        throw FreeStickException(status, 'FreeStick could not start: ${c.statusName(status).toDartString()}');
      }
      return FfiBackend._(c, out.value);
    } finally {
      calloc.free(options);
      calloc.free(out);
    }
  }

  static String _version(int v) => '${v >> 16}.${(v >> 8) & 0xff}.${v & 0xff}';

  final FreestickFunctions _c;
  Pointer<Void> _context;
  final Pointer<Uint32> _count = calloc<Uint32>();
  Pointer<FreestickEvent> _events = nullptr;
  int _eventCapacity = 0;
  Pointer<FreestickDeviceInfo> _info = calloc<FreestickDeviceInfo>();
  Pointer<Utf8> _name = calloc<Uint8>(512).cast<Utf8>();
  static const int _nameCapacity = 512;

  void _check(int status) {
    if (status == 0) return;
    if (_context == nullptr) throw StateError('FreeStick is closed');
    final message = _c.lastError(_context).toDartString();
    throw FreeStickException(status, message.isEmpty ? _c.statusName(status).toDartString() : message);
  }

  @override
  int get apiVersion => _c.apiVersion();

  @override
  String get coreVersion => _c.coreVersion().toDartString();

  @override
  int nowNanoseconds() => _c.nowNs();

  @override
  void update() => _check(_c.update(_context));

  @override
  List<ControllerEvent> readEvents(int maximum) {
    if (maximum <= 0) return const [];
    if (_eventCapacity < maximum) {
      if (_events != nullptr) calloc.free(_events);
      _events = calloc<FreestickEvent>(maximum);
      _eventCapacity = maximum;
    }
    _check(_c.readEvents(_context, _events, maximum, sizeOf<FreestickEvent>(), _count));
    final result = <ControllerEvent>[];
    for (var index = 0; index < _count.value; ++index) {
      final e = (_events + index).ref;
      final event = eventFromFields(
        sequence: e.sequence,
        observedNs: e.observedNs,
        sourceTimeNs: e.sourceTimeNs,
        type: e.type,
        deviceId: e.deviceId,
        elementId: e.elementId,
        input: e.input,
        action: e.action,
        value: e.value,
        previousValue: e.previousValue,
        rawValue: e.rawValue,
        rawMinimum: e.rawMinimum,
        rawMaximum: e.rawMaximum,
        rawValueSource: e.rawValueSource,
        sourceTime: e.sourceTime,
        sourceClock: e.sourceClock,
        sourceResolutionNs: e.sourceResolutionNs,
        lostCount: e.lostCount,
        connection: e.connection,
      );
      if (event != null) result.add(event);
    }
    return result;
  }

  @override
  void setRawInput(bool enabled) => _check(_c.setRawInput(_context, enabled ? 1 : 0));

  /// Calls [fill] with a buffer of [capacity] items, growing it while the C
  /// API answers that it is too small.
  List<int> _readInts<T extends NativeType>(int Function(Pointer<T> buffer, int capacity) fill,
      Pointer<T> Function(int count) allocate, int Function(Pointer<T> buffer, int index) read) {
    var capacity = 16;
    while (true) {
      final buffer = allocate(capacity);
      try {
        final status = fill(buffer, capacity);
        if (status == FreeStickException.bufferTooSmall) {
          capacity = _count.value;
          continue;
        }
        _check(status);
        return [for (var index = 0; index < _count.value; ++index) read(buffer, index)];
      } finally {
        calloc.free(buffer);
      }
    }
  }

  @override
  List<int> deviceIds() => _readInts<Uint32>((buffer, capacity) => _c.getDeviceIds(_context, buffer, capacity, _count),
      (count) => calloc<Uint32>(count), (buffer, index) => buffer[index]);

  String _deviceName(int id, int which) {
    final status = _c.getDeviceName(_context, id, which, _name, _nameCapacity, _count);
    if (status == FreeStickException.bufferTooSmall) {
      final length = _count.value;
      final buffer = calloc<Uint8>(length + 1).cast<Utf8>();
      try {
        _check(_c.getDeviceName(_context, id, which, buffer, length + 1, _count));
        return buffer.toDartString();
      } finally {
        calloc.free(buffer);
      }
    }
    _check(status);
    return _count.value == 0 ? '' : _name.toDartString();
  }

  @override
  ControllerInfo? controller(int id) {
    _info.ref.structSize = sizeOf<FreestickDeviceInfo>();
    final status = _c.getDeviceInfo(_context, id, _info);
    if (status == FreeStickException.notFound) return null;
    _check(status);
    final i = _info.ref;
    final inputs = _readInts<Int32>((buffer, capacity) => _c.getDeviceInputs(_context, id, buffer, capacity, _count),
        (count) => calloc<Int32>(count), (buffer, index) => buffer[index]);
    return ControllerInfo(
      id: i.deviceId,
      name: _deviceName(id, 0),
      vendorName: _deviceName(id, 1),
      productName: _deviceName(id, 2),
      api: ControllerApi.fromCode(i.api),
      vendorId: i.vendorId,
      productId: i.productId,
      vendorIdSource: InfoSource.fromCode(i.vendorIdSource),
      productIdSource: InfoSource.fromCode(i.productIdSource),
      vendorNameSource: InfoSource.fromCode(i.vendorNameSource),
      productNameSource: InfoSource.fromCode(i.productNameSource),
      elementCount: i.elementCount,
      buttonCount: i.buttonCount,
      axisCount: i.axisCount,
      hatCount: i.hatCount,
      triggerCount: i.triggerCount,
      unknownElementCount: i.unknownCount,
      elementsSource: InfoSource.fromCode(i.elementsSource),
      inputs: inputsFromCodes(inputs),
      mappingSource: MappingSource.fromCode(i.mappingSource),
      rawValueSource: InfoSource.fromCode(i.rawValueSource),
      forceFeedback: i.forceFeedback != 0,
      vibration: VibrationSupport(i.vibration),
      connection: i.connection,
    );
  }

  @override
  List<InputState> inputStates(int id) {
    var capacity = 64;
    while (true) {
      final buffer = calloc<FreestickInputState>(capacity);
      try {
        final status = _c.getInputStates(_context, id, buffer, capacity, sizeOf<FreestickInputState>(), _count);
        if (status == FreeStickException.notFound) return const [];
        if (status == FreeStickException.bufferTooSmall) {
          capacity = _count.value;
          continue;
        }
        _check(status);
        return [
          for (var index = 0; index < _count.value; ++index)
            () {
              final s = (buffer + index).ref;
              return inputStateFromFields(
                sequence: s.sequence,
                observedNs: s.observedNs,
                input: s.input,
                action: s.action,
                value: s.value,
                elementId: s.elementId,
              );
            }(),
        ];
      } finally {
        calloc.free(buffer);
      }
    }
  }

  @override
  List<ElementInfo> elements(int id) {
    var capacity = 32;
    while (true) {
      final buffer = calloc<FreestickElementInfo>(capacity);
      try {
        final status = _c.getElements(_context, id, buffer, capacity, sizeOf<FreestickElementInfo>(), _count);
        if (status == FreeStickException.notFound) return const [];
        if (status == FreeStickException.bufferTooSmall) {
          capacity = _count.value;
          continue;
        }
        _check(status);
        return [
          for (var index = 0; index < _count.value; ++index)
            () {
              final e = (buffer + index).ref;
              final count = e.inputCount < elementMaxInputs ? e.inputCount : elementMaxInputs;
              return ElementInfo(
                id: e.elementId,
                kind: ElementKind.fromCode(e.kind),
                kindSource: InfoSource.fromCode(e.kindSource),
                minimum: e.minimum,
                maximum: e.maximum,
                rangeSource: InfoSource.fromCode(e.rangeSource),
                usagePage: e.usagePage,
                usage: e.usage,
                usageSource: InfoSource.fromCode(e.usageSource),
                mappingSource: MappingSource.fromCode(e.mappingSource),
                hasReportedValue: e.hasReportedValue != 0,
                inputs: inputsFromCodes([for (var i = 0; i < count; ++i) e.inputs[i]]),
                label: e.usageSource == 0 ? '' : _label(e.usagePage, e.usage),
              );
            }(),
        ];
      } finally {
        calloc.free(buffer);
      }
    }
  }

  String _label(int usagePage, int usage) {
    // _count holds the number of elements being read.
    final length = calloc<Uint32>();
    try {
      final status = _c.elementLabel(usagePage, usage, _name, _nameCapacity, length);
      return status == 0 && length.value > 0 ? _name.toDartString() : '';
    } finally {
      calloc.free(length);
    }
  }

  @override
  void addButtonMapping(int vendorId, int productId, int elementId, ControllerInput input) =>
      _check(_c.addButtonMapping(_context, vendorId, productId, elementId, input.code));

  @override
  void addRangeMapping(int vendorId, int productId, int elementId, int minimum, int maximum, ControllerInput input,
          InputAction action) =>
      _check(_c.addRangeMapping(_context, vendorId, productId, elementId, minimum, maximum, input.code, action.code));

  @override
  void removeMappings(int vendorId, int productId) => _check(_c.removeMappings(_context, vendorId, productId));

  @override
  MappingSource mappingSource(int vendorId, int productId) {
    _check(_c.getMappingSource(_context, vendorId, productId, _count));
    return MappingSource.fromCode(_count.value);
  }

  @override
  int loadCommunityMappings(String text) {
    final bytes = utf8.encode(text);
    final buffer = malloc<Uint8>(bytes.length + 1);
    try {
      buffer.asTypedList(bytes.length).setAll(0, bytes);
      _check(_c.loadCommunityMappings(_context, buffer.cast<Utf8>(), bytes.length, _count));
      return _count.value;
    } finally {
      malloc.free(buffer);
    }
  }

  @override
  void rumble(int id) => _check(_c.rumble(_context, id));

  @override
  void vibrate(int id, double weak, double strong, int durationMilliseconds) =>
      _check(_c.vibrate(_context, id, weak, strong, durationMilliseconds));

  @override
  void stopVibration(int id) => _check(_c.stopVibration(_context, id));

  @override
  bool get canRequestDevices => false;

  @override
  Future<int> requestDevices() async => 0;

  @override
  void close() {
    if (_context == nullptr) return;
    _c.destroy(_context);
    _context = nullptr;
    calloc.free(_count);
    if (_events != nullptr) calloc.free(_events);
    _events = nullptr;
    calloc.free(_info);
    _info = nullptr;
    calloc.free(_name);
    _name = nullptr;
  }
}
