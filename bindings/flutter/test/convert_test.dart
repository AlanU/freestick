// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).

import 'package:flutter_test/flutter_test.dart';
import 'package:freestick/freestick.dart';
import 'package:freestick/src/core/convert.dart';

ControllerEvent? event({
  int type = eventButtonDown,
  int input = 1,
  int action = 1,
  int sourceTime = 0,
  int sourceClock = 0,
  int lostCount = 0,
}) =>
    eventFromFields(
      sequence: 7,
      observedNs: 1000,
      sourceTimeNs: 900,
      type: type,
      deviceId: 3,
      elementId: 0x90001,
      input: input,
      action: action,
      value: 1,
      previousValue: -1,
      rawValue: 734,
      rawMinimum: 0,
      rawMaximum: 1000,
      rawValueSource: 1,
      sourceTime: sourceTime,
      sourceClock: sourceClock,
      sourceResolutionNs: 10,
      lostCount: lostCount,
    );

void main() {
  test('input events', () {
    final down = event() as InputChanged;
    expect(down.sequence, 7);
    expect(down.deviceId, 3);
    expect(down.input, ControllerInput.a);
    expect(down.action, InputAction.pressed);
    expect(down.value, 1);
    expect(down.previousValue, -1);
    expect(down.mapped, isTrue);
    expect(down.sourceTime, isNull);

    final unknown = event(type: eventUnknownInput, input: 100) as InputChanged;
    expect(unknown.mapped, isFalse);
    expect(unknown.input, ControllerInput.unknownButton);
  });

  test('source times', () {
    final polled = (event(sourceTime: 2, sourceClock: 4) as InputChanged).sourceTime!;
    expect(polled.polled, isTrue);
    expect(polled.clock, SourceClock.browserPerformance);
    expect(polled.nanoseconds, 900);
    expect(polled.resolutionNanoseconds, 10);
    expect((event(sourceTime: 1, sourceClock: 1) as InputChanged).sourceTime!.polled, isFalse);
  });

  test('connections, raw input and lost events', () {
    expect(event(type: eventConnected), isA<ControllerConnected>());
    expect(event(type: eventDisconnected), isA<ControllerDisconnected>());
    final raw = event(type: eventRawInput) as RawInput;
    expect([raw.value, raw.minimum, raw.maximum], [734, 0, 1000]);
    expect(raw.valueSource, InfoSource.device);
    expect((event(type: eventOverflow, lostCount: 4) as EventsLost).count, 4);
  });

  test('values a newer library adds', () {
    expect(event(type: 99), isNull);
    expect((event(input: 999) as InputChanged).input, ControllerInput.unknown);
    expect(InfoSource.fromCode(42), InfoSource.unknown);
    expect(ControllerApi.fromCode(42), ControllerApi.unknown);
    expect(MappingSource.fromCode(42), MappingSource.none);
  });

  test('input codes are the C API codes', () {
    expect(ControllerInput.a.code, 1);
    expect(ControllerInput.misc1.code, 27);
    expect(ControllerInput.dpadUp.code, 40);
    expect(ControllerInput.leftX.code, 60);
    expect(ControllerInput.leftTrigger.code, 80);
    expect(ControllerInput.lastValueUp.code, 122);
    for (final input in ControllerInput.values) {
      expect(ControllerInput.fromCode(input.code), input);
    }
  });
}
