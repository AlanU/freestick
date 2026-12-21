// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
//
// The FFI backend against the C API test library (bindings/c, target
// FreeStickCTestHooks), which drives test controllers in place of a
// platform backend:
//
//   FREESTICK_C_TEST_LIBRARY=<build>/bindings-c/libfreestick_c_test_hooks.dylib flutter test
//
// Skipped without it.
@TestOn('vm')
library;

import 'dart:ffi';
import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:freestick/freestick.dart';
import 'package:freestick/src/ffi/bindings.dart';
import 'package:freestick/src/ffi/ffi_backend.dart';

typedef CreateNative = Int32 Function(Pointer<FreestickOptions>, Pointer<Pointer<Void>>);
typedef Create = int Function(Pointer<FreestickOptions>, Pointer<Pointer<Void>>);

const logitech = 0x046d;
const f310 = 0xc21d; // F310 in XInput mode, which FreeStick maps
const unknownVendor = 0xf5f5;
const unknownProduct = 0x0101;
const button1 = 0x00090001;
const button12 = 0x0009000c;
const zAxis = 0x00010032;
const xAxis = 0x00010030;

class Hooks {
  Hooks(DynamicLibrary library)
      : functions = FreestickFunctions(library),
        create = library.lookupFunction<CreateNative, Create>('freestick_test_create'),
        connect = library.lookupFunction<Uint32 Function(Uint32, Uint32), int Function(int, int)>('freestick_test_connect'),
        send = library
            .lookupFunction<Int32 Function(Uint32, Uint32, Int32), int Function(int, int, int)>('freestick_test_send'),
        disconnect = library.lookupFunction<Void Function(Uint32), void Function(int)>('freestick_test_disconnect');

  final FreestickFunctions functions;
  final Create create;
  final int Function(int, int) connect;
  final int Function(int, int, int) send;
  final void Function(int) disconnect;

  FfiBackend open({int capacity = 64, bool raw = false}) =>
      FfiBackend.create(functions, eventCapacity: capacity, rawInput: raw, create: create);
}

void main() {
  final path = Platform.environment['FREESTICK_C_TEST_LIBRARY'];
  final skip = path == null || path.isEmpty ? 'FREESTICK_C_TEST_LIBRARY is not set' : null;
  late Hooks hooks;
  late FfiBackend backend;
  final connected = <int>[];

  setUpAll(() {
    if (skip == null) hooks = Hooks(DynamicLibrary.open(path!));
  });
  setUp(() {
    if (skip == null) backend = hooks.open();
  });
  tearDown(() {
    if (skip != null) return;
    connected.forEach(hooks.disconnect);
    connected.clear();
    backend.close();
  });

  int plug(int vendor, int product) {
    final id = hooks.connect(vendor, product);
    connected.add(id);
    return id;
  }

  test('destroyAll closes the contexts left open on this thread', () {
    hooks.open().close();
    hooks.open(); // left open, as by an earlier run
    // setUp's backend and the one left open; the closed one is not counted.
    expect(hooks.functions.destroyAll(), 2);
    expect(hooks.functions.destroyAll(), 0);
    backend = hooks.open(); // for tearDown
    final id = plug(logitech, f310);
    backend.update();
    expect(backend.deviceIds(), contains(id));
  }, skip: skip);

  test('versions and the clock', () {
    expect(backend.apiVersion >> 16, 1);
    expect(backend.coreVersion, matches(RegExp(r'^\d+\.\d+\.\d+')));
    final now = backend.nowNanoseconds();
    expect(backend.nowNanoseconds(), greaterThanOrEqualTo(now));
  }, skip: skip);

  test('connection and input events', () {
    final id = plug(logitech, f310);
    hooks.send(id, button1, 1);
    hooks.send(id, button1, 0);
    hooks.send(id, button12, 1);
    hooks.send(id, zAxis, 255);
    final events = backend.readEvents(64);
    expect(events.map((e) => e.runtimeType), [ControllerConnected, InputChanged, InputChanged, InputChanged, InputChanged]);
    // A released button, a pressed and a resting trigger.
    hooks.send(id, zAxis, 0);
    expect([events[2], events[4], backend.readEvents(64).single].map((e) => (e as InputChanged).value), [0.0, 1.0, 0.0]);
    expect(events.first.deviceId, id);
    final press = events[1] as InputChanged;
    expect([press.input, press.action, press.value, press.elementId, press.mapped],
        [ControllerInput.a, InputAction.pressed, 1.0, button1, true]);
    expect((events[2] as InputChanged).action, InputAction.released);
    expect((events[3] as InputChanged).input, ControllerInput.dpadUp);
    expect((events[4] as InputChanged).input, ControllerInput.leftTrigger);
    expect(events.map((e) => e.sequence), [1, 2, 3, 4, 5]);
    expect(press.observedNanoseconds, lessThanOrEqualTo(backend.nowNanoseconds()));
    expect(backend.readEvents(64), isEmpty);
  }, skip: skip);

  test('connection numbers and input states', () {
    final first = plug(logitech, f310);
    expect(backend.controller(first)!.connection, 1);
    hooks.send(first, button1, 1);
    hooks.disconnect(first);
    connected.remove(first);
    expect(backend.inputStates(first), isEmpty);
    final second = plug(logitech, f310);
    expect(backend.controller(second)!.connection, 2);
    expect(backend.readEvents(64).map((e) => e.connection), [1, 1, 1, 2]);
    hooks.send(second, button1, 1);
    final press = backend.readEvents(64).single as InputChanged;
    final states = backend.inputStates(second);
    expect(states.map((s) => s.input), containsAllInOrder(backend.controller(second)!.inputs));
    final a = states.singleWhere((s) => s.input == ControllerInput.a);
    expect([a.isPressed, a.sequence, a.value, a.elementId, a.observedNanoseconds],
        [true, press.sequence, 1.0, button1, press.observedNanoseconds]);
    expect(states.where((s) => s.input != ControllerInput.a).any((s) => s.reported), isFalse);
  }, skip: skip);

  test('reads in parts and reports lost events', () {
    backend.close();
    backend = hooks.open(capacity: 3);
    final id = plug(unknownVendor, unknownProduct);
    for (var index = 0; index < 5; index++) {
      hooks.send(id, button1, index.isEven ? 1 : 0);
    }
    expect(backend.readEvents(2), hasLength(2));
    final rest = backend.readEvents(64);
    expect(rest.last, isA<EventsLost>().having((e) => e.count, 'count', 3));
  }, skip: skip);

  test('unmapped controllers, raw input and mappings', () {
    final id = plug(unknownVendor, unknownProduct);
    hooks.send(id, button1, 1);
    final unknown = backend.readEvents(64).whereType<InputChanged>().single;
    expect(unknown.mapped, isFalse);
    expect(unknown.input, ControllerInput.unknownButton);

    backend.setRawInput(true);
    hooks.send(id, xAxis, 1234);
    final raw = backend.readEvents(64).whereType<RawInput>().single;
    expect([raw.elementId, raw.value, raw.minimum, raw.maximum], [xAxis, 1234, -32768, 32767]);
    expect(raw.valueSource, InfoSource.device);
    backend.setRawInput(false);

    expect(backend.mappingSource(unknownVendor, unknownProduct), MappingSource.none);
    backend.addButtonMapping(unknownVendor, unknownProduct, button1, ControllerInput.b);
    expect(backend.mappingSource(unknownVendor, unknownProduct), MappingSource.application);
    hooks.send(id, button1, 0);
    hooks.send(id, button1, 1);
    final mapped = backend.readEvents(64).whereType<InputChanged>().last;
    expect([mapped.input, mapped.mapped], [ControllerInput.b, true]);
    backend.removeMappings(unknownVendor, unknownProduct);
    expect(backend.mappingSource(unknownVendor, unknownProduct), MappingSource.none);
  }, skip: skip);

  test('community mappings', () {
    String line(String guid, String name) =>
        '$guid,$name,a:b1,b:b0,leftx:a0,lefttrigger:a1,platform:Mac OS X,\n';
    const guid = '03000000f5f500000101000000010000';
    final id = plug(unknownVendor, unknownProduct);
    expect(backend.mappingSource(unknownVendor, unknownProduct), MappingSource.none);
    // A name outside ASCII: the length counts bytes.
    expect(backend.loadCommunityMappings(line(guid, 'Manette éàü')), 1);
    expect(backend.mappingSource(unknownVendor, unknownProduct), MappingSource.community);
    final elements = {for (final element in backend.elements(id)) element.id: element};
    expect(elements[button1]!.inputs, [ControllerInput.b]);
    expect(elements[button1]!.mappingSource, MappingSource.community);
    expect([for (final i in [button1, button12, zAxis, xAxis]) elements[i]!.label],
        ['Button 1', 'Button 12', 'Z axis', 'X axis']);
    expect(() => backend.loadCommunityMappings('not a list'),
        throwsA(isA<FreeStickException>().having((e) => e.status, 'status', FreeStickException.invalidArgument)));
    expect(backend.mappingSource(unknownVendor, unknownProduct), MappingSource.community);
    // Off in a new context; the test manager is shared, so leave it as found.
    backend.close();
    backend = FfiBackend.create(hooks.functions,
        eventCapacity: 64, rawInput: false, disabledFallbacks: 1, create: hooks.create);
    expect(backend.mappingSource(unknownVendor, unknownProduct), MappingSource.none);
    backend.close();
    backend = hooks.open();
    backend.loadCommunityMappings(line(guid.replaceFirst('f5f5', 'f4f4'), 'Another'));
    expect(backend.mappingSource(unknownVendor, unknownProduct), MappingSource.none);
  }, skip: skip);

  test('controller and element queries', () {
    final id = plug(logitech, f310);
    expect(backend.deviceIds(), [id]);
    final info = backend.controller(id)!;
    expect([info.id, info.vendorId, info.productId], [id, logitech, f310]);
    expect(info.vendorIdSource, InfoSource.device);
    expect(info.hasRealIds, isTrue);
    expect(info.elementCount, 4);
    expect(info.mappingSource, MappingSource.builtIn);
    expect(info.inputs, containsAll([ControllerInput.a, ControllerInput.dpadUp, ControllerInput.leftTrigger]));
    final elements = backend.elements(id);
    expect(elements.map((e) => e.id), containsAll([button1, button12, zAxis, xAxis]));
    final x = elements.firstWhere((e) => e.id == xAxis);
    expect([x.minimum, x.maximum, x.usagePage, x.usage], [-32768, 32767, 1, 0x30]);
    expect(backend.controller(id + 1000), isNull);
    expect(backend.elements(id + 1000), isEmpty);
  }, skip: skip);

  test('errors carry the C status', () {
    expect(() => backend.rumble(9999),
        throwsA(isA<FreeStickException>().having((e) => e.status, 'status', FreeStickException.notFound)));
    final id = plug(logitech, f310);
    expect(() => backend.vibrate(id, 0.5, 0.5, 100),
        throwsA(isA<FreeStickException>().having((e) => e.status, 'status', FreeStickException.unsupported)));
  }, skip: skip);

  test('closed contexts', () {
    backend.close();
    expect(backend.update, throwsStateError);
    expect(() => backend.readEvents(8), throwsStateError);
    backend = hooks.open();
  }, skip: skip);
}
