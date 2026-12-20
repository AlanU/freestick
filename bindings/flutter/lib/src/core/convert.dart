// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
//
// Builds Dart values from the C API's fields, for the FFI and web backends.

import 'models.dart';
import 'types.dart';

const int eventConnected = 1;
const int eventDisconnected = 2;
const int eventButtonDown = 3;
const int eventButtonUp = 4;
const int eventMove = 5;
const int eventUnknownInput = 6;
const int eventRawInput = 7;
const int eventOverflow = 8;

/// The fields of a freestick_event, in C order.
ControllerEvent? eventFromFields({
  required int sequence,
  required int observedNs,
  required int sourceTimeNs,
  required int type,
  required int deviceId,
  required int elementId,
  required int input,
  required int action,
  required double value,
  required double previousValue,
  required int rawValue,
  required int rawMinimum,
  required int rawMaximum,
  required int rawValueSource,
  required int sourceTime,
  required int sourceClock,
  required int sourceResolutionNs,
  required int lostCount,
  int connection = 0,
}) {
  final time = sourceTime == 0
      ? null
      : SourceTime(
          nanoseconds: sourceTimeNs,
          clock: SourceClock.fromCode(sourceClock),
          polled: sourceTime == 2,
          resolutionNanoseconds: sourceResolutionNs,
        );
  switch (type) {
    case eventConnected:
      return ControllerConnected(
          sequence: sequence, deviceId: deviceId, observedNanoseconds: observedNs, connection: connection);
    case eventDisconnected:
      return ControllerDisconnected(
          sequence: sequence, deviceId: deviceId, observedNanoseconds: observedNs, connection: connection);
    case eventButtonDown:
    case eventButtonUp:
    case eventMove:
    case eventUnknownInput:
      return InputChanged(
        sequence: sequence,
        deviceId: deviceId,
        observedNanoseconds: observedNs,
        connection: connection,
        input: ControllerInput.fromCode(input),
        action: InputAction.fromCode(action),
        value: value,
        previousValue: previousValue,
        elementId: elementId,
        mapped: type != eventUnknownInput,
        sourceTime: time,
      );
    case eventRawInput:
      return RawInput(
        sequence: sequence,
        deviceId: deviceId,
        observedNanoseconds: observedNs,
        connection: connection,
        elementId: elementId,
        value: rawValue,
        minimum: rawMinimum,
        maximum: rawMaximum,
        valueSource: InfoSource.fromCode(rawValueSource),
        sourceTime: time,
      );
    case eventOverflow:
      return EventsLost(sequence: sequence, observedNanoseconds: observedNs, count: lostCount);
    default:
      return null; // a kind of event this package does not know
  }
}

List<ControllerInput> inputsFromCodes(Iterable<int> codes) =>
    [for (final code in codes) ControllerInput.fromCode(code)];

/// The fields of a freestick_input_state.
InputState inputStateFromFields({
  required int sequence,
  required int observedNs,
  required int input,
  required int action,
  required double value,
  required int elementId,
}) =>
    InputState(
      input: ControllerInput.fromCode(input),
      action: InputAction.fromCode(action),
      value: value,
      elementId: elementId,
      sequence: sequence,
      observedNanoseconds: observedNs,
    );
