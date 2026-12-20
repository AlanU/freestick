// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).

import 'types.dart';

/// Something FreeStick reported. Events arrive in order; [sequence]
/// increases by one per event, lost events included.
sealed class ControllerEvent {
  const ControllerEvent({
    required this.sequence,
    required this.deviceId,
    required this.observedNanoseconds,
  });

  final int sequence;

  /// The controller, as listed by [FreeStick.deviceIds]. 0 for
  /// [EventsLost].
  final int deviceId;

  /// When FreeStick queued the event, on the clock of
  /// `FreeStick.nowNanoseconds()` (native) or `performance.now()` scaled to
  /// nanoseconds (web). Compare it only with that clock, for example to see
  /// how long an event waited before it was read.
  final int observedNanoseconds;
}

/// A controller connected.
final class ControllerConnected extends ControllerEvent {
  const ControllerConnected({required super.sequence, required super.deviceId, required super.observedNanoseconds});
}

/// A controller disconnected.
final class ControllerDisconnected extends ControllerEvent {
  const ControllerDisconnected({required super.sequence, required super.deviceId, required super.observedNanoseconds});
}

/// A mapped, normalized input: a button or D-pad press or release, or an
/// axis or trigger move.
final class InputChanged extends ControllerEvent {
  const InputChanged({
    required super.sequence,
    required super.deviceId,
    required super.observedNanoseconds,
    required this.input,
    required this.action,
    required this.value,
    required this.previousValue,
    required this.elementId,
    required this.mapped,
    this.sourceTime,
  });

  final ControllerInput input;
  final InputAction action;

  /// FreeStick's normalized value. Buttons are 1 when pressed; at rest
  /// backends differ (0 or -1), so use [action]. Sticks are -1 to 1. Triggers
  /// are 1 when fully pressed and -1 or 0 at rest, depending on the backend.
  /// Each stick learns its resting dead zone in the first moments after it
  /// connects, so early movements can read as centred.
  final double value;
  final double previousValue;

  /// The element that changed.
  final int elementId;

  /// False for an element without a mapping ([input] is then one of the
  /// `unknown…` inputs).
  final bool mapped;
  final SourceTime? sourceTime;

  bool get isPress => action == InputAction.pressed;
  bool get isRelease => action == InputAction.released;
}

/// An element value before mapping and normalization, when raw input is on
/// ([FreeStick.setRawInput]) and the backend reports raw values.
final class RawInput extends ControllerEvent {
  const RawInput({
    required super.sequence,
    required super.deviceId,
    required super.observedNanoseconds,
    required this.elementId,
    required this.value,
    required this.minimum,
    required this.maximum,
    required this.valueSource,
    this.sourceTime,
  });

  final int elementId;
  final int value;
  final int minimum;
  final int maximum;

  /// [InfoSource.device]: the value from the controller's report;
  /// [InfoSource.platform]: a value the platform processed.
  final InfoSource valueSource;
  final SourceTime? sourceTime;
}

/// Events were lost because they were not read in time. Re-read
/// [FreeStick.deviceIds]: connections may have been lost too.
final class EventsLost extends ControllerEvent {
  const EventsLost({
    required super.sequence,
    required super.observedNanoseconds,
    required this.count,
  }) : super(deviceId: 0);

  final int count;
}

/// What FreeStick knows about a connected controller. Each value comes with
/// its source; nothing is guessed.
class ControllerInfo {
  const ControllerInfo({
    required this.id,
    required this.name,
    required this.vendorName,
    required this.productName,
    required this.api,
    required this.vendorId,
    required this.productId,
    required this.vendorIdSource,
    required this.productIdSource,
    required this.vendorNameSource,
    required this.productNameSource,
    required this.elementCount,
    required this.buttonCount,
    required this.axisCount,
    required this.hatCount,
    required this.triggerCount,
    required this.unknownElementCount,
    required this.elementsSource,
    required this.inputs,
    required this.mappingSource,
    required this.rawValueSource,
    required this.forceFeedback,
    required this.vibration,
  });

  final int id;

  /// The name FreeStick shows for the controller; empty when unknown.
  final String name;
  final String vendorName;
  final String productName;
  final ControllerApi api;
  final int vendorId;
  final int productId;
  final InfoSource vendorIdSource;
  final InfoSource productIdSource;
  final InfoSource vendorNameSource;
  final InfoSource productNameSource;
  final int elementCount;
  final int buttonCount;
  final int axisCount;
  final int hatCount;
  final int triggerCount;

  /// Elements whose kind is not reported.
  final int unknownElementCount;
  final InfoSource elementsSource;

  /// The named inputs the controller has.
  final List<ControllerInput> inputs;
  final MappingSource mappingSource;

  /// Where raw values come from; [InfoSource.unknown] when the backend
  /// reports none.
  final InfoSource rawValueSource;

  /// The platform reports that it can rumble the controller.
  final bool forceFeedback;
  final VibrationSupport vibration;

  /// Whether [vendorId] and [productId] are real (not stand-ins or unknown).
  bool get hasRealIds =>
      (vendorIdSource == InfoSource.device || vendorIdSource == InfoSource.platform) &&
      (productIdSource == InfoSource.device || productIdSource == InfoSource.platform);
}

/// One element (button, axis, hat or trigger) of a controller.
class ElementInfo {
  const ElementInfo({
    required this.id,
    required this.kind,
    required this.kindSource,
    required this.minimum,
    required this.maximum,
    required this.rangeSource,
    required this.usagePage,
    required this.usage,
    required this.usageSource,
    required this.mappingSource,
    required this.hasReportedValue,
    required this.inputs,
  });

  final int id;
  final ElementKind kind;
  final InfoSource kindSource;
  final int minimum;
  final int maximum;
  final InfoSource rangeSource;

  /// The HID usage page and usage, when [usageSource] is not
  /// [InfoSource.unknown].
  final int usagePage;
  final int usage;
  final InfoSource usageSource;
  final MappingSource mappingSource;
  final bool hasReportedValue;

  /// The named inputs the element is mapped to.
  final List<ControllerInput> inputs;
}

/// A FreeStick call failed. [status] is the C API's status code.
class FreeStickException implements Exception {
  const FreeStickException(this.status, this.message);

  final int status;
  final String message;

  static const invalidArgument = 1;
  static const notFound = 2;
  static const bufferTooSmall = 3;
  static const unsupported = 4;
  static const versionMismatch = 5;
  static const wrongThread = 6;
  static const outOfMemory = 7;
  static const internal = 8;

  /// FreeStick is not available on this platform or could not be loaded.
  static const unavailable = 100;

  @override
  String toString() => 'FreeStickException($status): $message';
}
