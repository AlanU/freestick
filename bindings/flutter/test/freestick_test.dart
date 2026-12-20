// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).

import 'package:flutter_test/flutter_test.dart';
import 'package:freestick/freestick.dart';
import 'package:freestick/src/core/backend.dart';
import 'package:freestick/src/core/freestick.dart' show freeStickWithBackend;

class FakeBackend implements FreeStickBackend {
  final calls = <String>[];

  @override
  int get apiVersion => 0x010000;
  @override
  String get coreVersion => '1.0.0';
  @override
  int nowNanoseconds() => 1;
  @override
  void update() => calls.add('update');
  @override
  List<ControllerEvent> readEvents(int maximum) {
    calls.add('read $maximum');
    return const [];
  }

  @override
  void setRawInput(bool enabled) => calls.add('raw $enabled');
  @override
  List<int> deviceIds() => const [];
  @override
  ControllerInfo? controller(int id) => null;
  @override
  List<ElementInfo> elements(int id) => const [];
  @override
  List<InputState> inputStates(int id) => const [];
  @override
  void addButtonMapping(int vendorId, int productId, int elementId, ControllerInput input) =>
      calls.add('button $vendorId $productId $elementId ${input.name}');
  @override
  void addRangeMapping(int vendorId, int productId, int elementId, int minimum, int maximum, ControllerInput input,
          InputAction action) =>
      calls.add('range $elementId $minimum..$maximum ${input.name} ${action.name}');
  @override
  void removeMappings(int vendorId, int productId) => calls.add('remove');
  @override
  MappingSource mappingSource(int vendorId, int productId) => MappingSource.application;
  @override
  int loadCommunityMappings(String text) => text.length;
  @override
  void rumble(int id) => calls.add('rumble $id');
  @override
  void vibrate(int id, double weak, double strong, int durationMilliseconds) =>
      calls.add('vibrate $id $weak $strong $durationMilliseconds');
  @override
  void stopVibration(int id) => calls.add('stop $id');
  @override
  bool get canRequestDevices => false;
  @override
  Future<int> requestDevices() async => 0;
  @override
  void close() => calls.add('close');
}

class FakeHost extends FreeStickHost {
  FakeHost(this.calls);
  final List<String> calls;

  @override
  Future<void> attach() async => calls.add('attach');
  @override
  Future<void> detach() async => calls.add('detach');
}

void main() {
  test('forwards calls and converts arguments', () async {
    final backend = FakeBackend();
    final freestick = freeStickWithBackend(backend);
    freestick.update();
    freestick.readEvents();
    freestick.vibrate(2, weak: 0.25, strong: 1, duration: const Duration(milliseconds: 150));
    freestick.addRangeMapping(vendorId: 1, productId: 2, elementId: 3, minimum: 0, maximum: 7, input: ControllerInput.dpadUp,
        action: InputAction.pressed);
    expect(backend.calls, ['update', 'read 256', 'vibrate 2 0.25 1.0 150', 'range 3 0..7 dpadUp pressed']);
    expect(freestick.mappingSource(vendorId: 1, productId: 2), MappingSource.application);
    expect(freestick.loadCommunityMappings('list'), 4);
    expect(await freestick.requestDevices(), 0);
  });

  test('close detaches the host first and is final', () async {
    final backend = FakeBackend();
    final previous = FreeStickHost.current;
    FreeStickHost.current = FakeHost(backend.calls);
    try {
      final freestick = freeStickWithBackend(backend);
      await freestick.close();
      await freestick.close();
      expect(backend.calls, ['detach', 'close']);
      expect(freestick.isClosed, isTrue);
      expect(freestick.update, throwsStateError);
      expect(() => freestick.deviceIds, throwsStateError);
    } finally {
      FreeStickHost.current = previous;
    }
  });

  test('open rejects an empty queue', () {
    expect(() => FreeStick.open(eventCapacity: 0), throwsArgumentError);
  });
}
