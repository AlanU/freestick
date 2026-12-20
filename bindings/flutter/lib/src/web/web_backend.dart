// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
//
// The browser backend: FreeStick compiled to WebAssembly (bindings/c,
// target FreeStickCWeb), called through JavaScript interop. There is no
// FFI in the browser; structs are read from the module's memory.

import 'dart:async';
import 'dart:convert';
import 'dart:js_interop';
import 'dart:js_interop_unsafe';
import 'dart:typed_data';

import '../core/backend.dart';
import '../core/convert.dart';
import '../core/freestick.dart';
import '../core/models.dart';
import '../core/types.dart';

const int _bindingsApiVersion = 0x010000;
const int _optionsSize = 20;
const int _eventSize = 88;
const int _deviceInfoSize = 88;
const int _elementInfoSize = 80;
const int _inputStateSize = 32;
const int _scratchSize = 1024;
const int _labelCapacity = 64;

extension type _Module(JSObject _) implements JSObject {
  JSNumber call(String name, [List<JSAny?> arguments = const []]) =>
      callMethodVarArgs<JSNumber>('_$name'.toJS, arguments);

  /// For functions that return nothing.
  void callVoid(String name, [List<JSAny?> arguments = const []]) =>
      callMethodVarArgs<JSAny?>('_$name'.toJS, arguments);
  JSUint8Array get heap => getProperty<JSUint8Array>('HEAPU8'.toJS);
  String utf8(int pointer) => callMethod<JSString>('UTF8ToString'.toJS, pointer.toJS).toDart;
  JSObject? glue(String name) => getProperty<JSObject?>(name.toJS);
}

Future<void> _loadScript(String url) {
  final completer = Completer<void>();
  final document = globalContext.getProperty<JSObject>('document'.toJS);
  final script = document.callMethod<JSObject>('createElement'.toJS, 'script'.toJS);
  script.setProperty('src'.toJS, url.toJS);
  script.callMethod<JSAny?>('addEventListener'.toJS, 'load'.toJS, ((JSAny _) => completer.complete()).toJS);
  script.callMethod<JSAny?>('addEventListener'.toJS, 'error'.toJS,
      ((JSAny _) => completer.completeError(
          FreeStickException(FreeStickException.unavailable, 'The FreeStick module could not be loaded from $url'))).toJS);
  document.getProperty<JSObject>('head'.toJS).callMethod<JSAny?>('appendChild'.toJS, script);
  return completer.future;
}

_Module? _module;

// A hot restart keeps the page: the module the earlier run loaded is reused,
// so its contexts can be closed (closeLeftoverContexts).
const _moduleProperty = 'freestickModuleInstance';

Future<_Module> _loadModule() async {
  if (_module != null) return _module!;
  final loaded = globalContext.getProperty<JSObject?>(_moduleProperty.toJS);
  if (loaded != null) return _module = _Module(loaded);
  final url = FreeStick.webModuleUrl;
  if (!globalContext.has('createFreeStickModule')) await _loadScript(url);
  final base = url.substring(0, url.lastIndexOf('/') + 1);
  final config = JSObject()
    ..setProperty('locateFile'.toJS, ((JSString path, JSAny? _) => '$base${path.toDart}'.toJS).toJS);
  final promise = globalContext.callMethod<JSPromise<JSObject>>('createFreeStickModule'.toJS, config);
  final instance = await promise.toDart;
  globalContext.setProperty(_moduleProperty.toJS, instance);
  return _module = _Module(instance);
}

Future<int> closeLeftoverContexts() async {
  try {
    return (await _loadModule()).call('freestick_destroy_all').toDartInt;
  } on Object {
    return 0; // opening FreeStick reports it
  }
}

Future<FreeStickBackend> createFreeStickBackend(
    {required int eventCapacity, required bool rawInput, required int disabledFallbacks}) async {
  final module = await _loadModule();
  final backend = WebBackend._create(module, eventCapacity, rawInput, disabledFallbacks);
  // Start WebHID: it opens the controllers this page was granted before, which
  // then arrive as connect events. Not awaited: the browser may take its time
  // (or, headless, never answer), and the Gamepad API works without it.
  final webHid = module.glue('freestickWebHID');
  if (webHid != null && webHid.getProperty<JSBoolean>('supported'.toJS).toDart) {
    unawaited(webHid.callMethod<JSPromise<JSAny?>>('start'.toJS).toDart.then<void>((_) {}, onError: (Object _) {
      // WebHID unavailable (a permissions policy, for example): the Gamepad API remains.
    }));
  }
  return backend;
}

// 64-bit fields, read as two halves: compiled to JavaScript, ByteData has no
// 64-bit accessors. Exact up to 2^53, which nanosecond clocks that start
// with the page and event counts stay below.
int _uint64(ByteData data, int offset) =>
    data.getUint32(offset + 4, Endian.little) * 0x100000000 + data.getUint32(offset, Endian.little);

int _int64(ByteData data, int offset) =>
    data.getInt32(offset + 4, Endian.little) * 0x100000000 + data.getUint32(offset, Endian.little);

class WebBackend implements FreeStickBackend {
  WebBackend._(this._m, this._context, this._scratch);

  factory WebBackend._create(_Module m, int eventCapacity, bool rawInput, int disabledFallbacks) {
    final version = m.call('freestick_api_version').toDartInt;
    if (version >> 16 != _bindingsApiVersion >> 16) {
      throw FreeStickException(FreeStickException.versionMismatch, 'The FreeStick module has another C API version');
    }
    final scratch = m.call('malloc', [_scratchSize.toJS]).toDartInt;
    final options = m.call('malloc', [_optionsSize.toJS]).toDartInt;
    final out = m.call('malloc', [4.toJS]).toDartInt;
    try {
      final data = _view(m, options, _optionsSize);
      data.setUint32(0, _optionsSize, Endian.little);
      data.setUint32(4, _bindingsApiVersion, Endian.little);
      data.setUint32(8, eventCapacity, Endian.little);
      data.setUint32(12, rawInput ? 1 : 0, Endian.little);
      data.setUint32(16, disabledFallbacks, Endian.little);
      final status = m.call('freestick_create', [options.toJS, out.toJS]).toDartInt;
      if (status != 0) {
        m.callVoid('free', [scratch.toJS]);
        throw FreeStickException(status, 'FreeStick could not start: ${m.utf8(m.call('freestick_status_name', [status.toJS]).toDartInt)}');
      }
      return WebBackend._(m, _view(m, out, 4).getUint32(0, Endian.little), scratch);
    } finally {
      m.callVoid('free', [options.toJS]);
      m.callVoid('free', [out.toJS]);
    }
  }

  static ByteData _view(_Module m, int pointer, int length) =>
      ByteData.sublistView(m.heap.toDart, pointer, pointer + length);

  final _Module _m;
  int _context;
  final int _scratch; // count at 0, buffers after 16

  List<JSAny?> _arguments(List<Object> arguments) => [
        for (final argument in arguments) argument is double ? argument.toJS : (argument as int).toJS,
      ];

  int _call(String name, List<Object> arguments) => _m.call(name, _arguments(arguments)).toDartInt;

  void _callVoid(String name, List<Object> arguments) => _m.callVoid(name, _arguments(arguments));

  int get _count => _view(_m, _scratch, 4).getUint32(0, Endian.little);

  void _check(int status) {
    if (status == 0) return;
    if (_context == 0) throw StateError('FreeStick is closed');
    final message = _m.utf8(_call('freestick_last_error', [_context]));
    throw FreeStickException(status, message.isEmpty ? _m.utf8(_call('freestick_status_name', [status])) : message);
  }

  /// Runs [body] with a module buffer of [size] bytes.
  T _withBuffer<T>(int size, T Function(int pointer) body) {
    if (size <= _scratchSize - 16) return body(_scratch + 16);
    final pointer = _call('malloc', [size]);
    try {
      return body(pointer);
    } finally {
      _callVoid('free', [pointer]);
    }
  }

  @override
  int get apiVersion => _call('freestick_api_version', const []);

  @override
  String get coreVersion => _m.utf8(_call('freestick_core_version', const []));

  @override
  int nowNanoseconds() {
    // freestick_now_ns returns a 64-bit integer, which the module gives as a BigInt.
    final value = _m.callMethodVarArgs<JSAny>('_freestick_now_ns'.toJS, const []);
    return value.isA<JSNumber>()
        ? (value as JSNumber).toDartInt
        : int.parse(globalContext.callMethod<JSString>('String'.toJS, value).toDart);
  }

  @override
  void update() => _check(_call('freestick_update', [_context]));

  @override
  List<ControllerEvent> readEvents(int maximum) {
    if (maximum <= 0) return const [];
    return _withBuffer(maximum * _eventSize, (pointer) {
      _check(_call('freestick_read_events', [_context, pointer, maximum, _eventSize, _scratch]));
      final count = _count;
      final data = _view(_m, pointer, count * _eventSize);
      final result = <ControllerEvent>[];
      for (var index = 0; index < count; ++index) {
        final o = index * _eventSize;
        int u32(int at) => data.getUint32(o + at, Endian.little);
        int i32(int at) => data.getInt32(o + at, Endian.little);
        final event = eventFromFields(
          sequence: _uint64(data, o),
          observedNs: _int64(data, o + 8),
          sourceTimeNs: _int64(data, o + 16),
          type: u32(24),
          deviceId: u32(28),
          elementId: u32(32),
          input: i32(36),
          action: u32(40),
          value: data.getFloat32(o + 44, Endian.little),
          previousValue: data.getFloat32(o + 48, Endian.little),
          rawValue: i32(52),
          rawMinimum: i32(56),
          rawMaximum: i32(60),
          rawValueSource: u32(64),
          sourceTime: u32(68),
          sourceClock: u32(72),
          sourceResolutionNs: u32(76),
          lostCount: u32(80),
          connection: u32(84),
        );
        if (event != null) result.add(event);
      }
      return result;
    });
  }

  @override
  void setRawInput(bool enabled) => _check(_call('freestick_set_raw_input', [_context, enabled ? 1 : 0]));

  List<int> _readInts(String function, List<int> leading, {required bool signed}) {
    var capacity = 32;
    while (true) {
      final again = _withBuffer(capacity * 4, (pointer) {
        final status = _call(function, [_context, ...leading, pointer, capacity, _scratch]);
        if (status == FreeStickException.bufferTooSmall) return null;
        _check(status);
        final data = _view(_m, pointer, _count * 4);
        return [
          for (var index = 0; index < _count; ++index)
            signed ? data.getInt32(index * 4, Endian.little) : data.getUint32(index * 4, Endian.little),
        ];
      });
      if (again != null) return again;
      capacity = _count;
    }
  }

  @override
  List<int> deviceIds() => _readInts('freestick_get_device_ids', const [], signed: false);

  String _name(int id, int which) {
    var capacity = 256;
    while (true) {
      final name = _withBuffer(capacity, (pointer) {
        final status = _call('freestick_get_device_name', [_context, id, which, pointer, capacity, _scratch]);
        if (status == FreeStickException.bufferTooSmall) return null;
        _check(status);
        return _count == 0 ? '' : _m.utf8(pointer);
      });
      if (name != null) return name;
      capacity = _count + 1;
    }
  }

  @override
  ControllerInfo? controller(int id) {
    final info = _withBuffer(_deviceInfoSize, (pointer) {
      _view(_m, pointer, 4).setUint32(0, _deviceInfoSize, Endian.little);
      final status = _call('freestick_get_device_info', [_context, id, pointer]);
      if (status == FreeStickException.notFound) return null;
      _check(status);
      final data = _view(_m, pointer, _deviceInfoSize);
      return [for (var index = 0; index < _deviceInfoSize ~/ 4; ++index) data.getUint32(index * 4, Endian.little)];
    });
    if (info == null) return null;
    final inputs = _readInts('freestick_get_device_inputs', [id], signed: true);
    return ControllerInfo(
      id: info[1],
      name: _name(id, 0),
      vendorName: _name(id, 1),
      productName: _name(id, 2),
      api: ControllerApi.fromCode(info[2]),
      vendorId: info[3],
      productId: info[4],
      vendorIdSource: InfoSource.fromCode(info[5]),
      productIdSource: InfoSource.fromCode(info[6]),
      vendorNameSource: InfoSource.fromCode(info[7]),
      productNameSource: InfoSource.fromCode(info[8]),
      elementCount: info[9],
      buttonCount: info[10],
      axisCount: info[11],
      hatCount: info[12],
      triggerCount: info[13],
      unknownElementCount: info[14],
      elementsSource: InfoSource.fromCode(info[15]),
      inputs: inputsFromCodes(inputs),
      mappingSource: MappingSource.fromCode(info[17]),
      rawValueSource: InfoSource.fromCode(info[18]),
      forceFeedback: info[19] != 0,
      vibration: VibrationSupport(info[20]),
      connection: info[21],
    );
  }

  @override
  List<InputState> inputStates(int id) {
    var capacity = 64;
    while (true) {
      final result = _withBuffer(capacity * _inputStateSize, (pointer) {
        final status =
            _call('freestick_get_input_states', [_context, id, pointer, capacity, _inputStateSize, _scratch]);
        if (status == FreeStickException.notFound) return const <InputState>[];
        if (status == FreeStickException.bufferTooSmall) return null;
        _check(status);
        final data = _view(_m, pointer, _count * _inputStateSize);
        return [
          for (var index = 0; index < _count; ++index)
            () {
              final o = index * _inputStateSize;
              return inputStateFromFields(
                sequence: _uint64(data, o),
                observedNs: _int64(data, o + 8),
                input: data.getInt32(o + 16, Endian.little),
                action: data.getUint32(o + 20, Endian.little),
                value: data.getFloat32(o + 24, Endian.little),
                elementId: data.getUint32(o + 28, Endian.little),
              );
            }(),
        ];
      });
      if (result != null) return result;
      capacity = _count;
    }
  }

  // A usage's label, in the buffer at [pointer] (its length at the start).
  String _label(int usagePage, int usage, int pointer) {
    final status = _call('freestick_element_label', [usagePage, usage, pointer + 4, _labelCapacity - 4, pointer]);
    final length = _view(_m, pointer, 4).getUint32(0, Endian.little);
    return status == 0 && length > 0 ? _m.utf8(pointer + 4) : '';
  }

  @override
  List<ElementInfo> elements(int id) {
    var capacity = 32;
    while (true) {
      final result = _withBuffer(capacity * _elementInfoSize + _labelCapacity, (pointer) {
        final status = _call('freestick_get_elements', [_context, id, pointer, capacity, _elementInfoSize, _scratch]);
        if (status == FreeStickException.notFound) return const <ElementInfo>[];
        if (status == FreeStickException.bufferTooSmall) return null;
        _check(status);
        final data = _view(_m, pointer, _count * _elementInfoSize);
        return [
          for (var index = 0; index < _count; ++index)
            () {
              final o = index * _elementInfoSize;
              int u32(int at) => data.getUint32(o + at, Endian.little);
              final inputCount = u32(44) < 8 ? u32(44) : 8;
              return ElementInfo(
                id: u32(0),
                kind: ElementKind.fromCode(u32(4)),
                kindSource: InfoSource.fromCode(u32(8)),
                minimum: data.getInt32(o + 12, Endian.little),
                maximum: data.getInt32(o + 16, Endian.little),
                rangeSource: InfoSource.fromCode(u32(20)),
                usagePage: u32(24),
                usage: u32(28),
                usageSource: InfoSource.fromCode(u32(32)),
                mappingSource: MappingSource.fromCode(u32(36)),
                hasReportedValue: u32(40) != 0,
                inputs: inputsFromCodes([for (var i = 0; i < inputCount; ++i) data.getInt32(o + 48 + i * 4, Endian.little)]),
                label: u32(32) == 0 ? '' : _label(u32(24), u32(28), pointer + capacity * _elementInfoSize),
              );
            }(),
        ];
      });
      if (result != null) return result;
      capacity = _count;
    }
  }

  @override
  void addButtonMapping(int vendorId, int productId, int elementId, ControllerInput input) =>
      _check(_call('freestick_add_button_mapping', [_context, vendorId, productId, elementId, input.code]));

  @override
  void addRangeMapping(int vendorId, int productId, int elementId, int minimum, int maximum, ControllerInput input,
          InputAction action) =>
      _check(_call('freestick_add_range_mapping',
          [_context, vendorId, productId, elementId, minimum, maximum, input.code, action.code]));

  @override
  void removeMappings(int vendorId, int productId) =>
      _check(_call('freestick_remove_mappings', [_context, vendorId, productId]));

  @override
  MappingSource mappingSource(int vendorId, int productId) {
    _check(_call('freestick_get_mapping_source', [_context, vendorId, productId, _scratch]));
    return MappingSource.fromCode(_count);
  }

  @override
  int loadCommunityMappings(String text) {
    final bytes = utf8.encode(text);
    return _withBuffer(bytes.length + 1, (pointer) {
      // The module's memory may have moved when the buffer was made.
      _m.heap.toDart.setAll(pointer, bytes);
      _check(_call('freestick_load_community_mappings', [_context, pointer, bytes.length, _scratch]));
      return _count;
    });
  }

  @override
  void rumble(int id) => _check(_call('freestick_rumble', [_context, id]));

  @override
  void vibrate(int id, double weak, double strong, int durationMilliseconds) =>
      _check(_call('freestick_vibrate', [_context, id, weak, strong, durationMilliseconds]));

  @override
  void stopVibration(int id) => _check(_call('freestick_stop_vibration', [_context, id]));

  @override
  bool get canRequestDevices {
    final webHid = _m.glue('freestickWebHID');
    return webHid != null && webHid.getProperty<JSBoolean>('supported'.toJS).toDart;
  }

  @override
  Future<int> requestDevices() async {
    if (!canRequestDevices) return 0;
    final granted =
        await _m.glue('freestickWebHID')!.callMethod<JSPromise<JSNumber>>('requestDevice'.toJS).toDart;
    return granted.toDartInt;
  }

  @override
  void close() {
    if (_context == 0) return;
    _callVoid('freestick_destroy', [_context]);
    _context = 0;
    _callVoid('free', [_scratch]);
  }
}
