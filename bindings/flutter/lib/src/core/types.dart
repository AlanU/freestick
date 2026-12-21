// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
//
// Values that FreeStick reports. Every enum keeps the C API's numbering
// (bindings/c/include/freestick_c.h); values a newer library reports that
// this package does not know arrive as the enum's `unknown` value.

/// Where a piece of information comes from.
enum InfoSource {
  /// Not reported.
  unknown(0),

  /// The controller itself, for example its HID descriptor or reports.
  device(1),

  /// The platform API, which may process or rename it.
  platform(2),

  /// A FreeStick mapping.
  mapping(3),

  /// Seen at run time.
  observed(4),

  /// A stand-in value where the platform gives none.
  substitute(5);

  const InfoSource(this.code);
  final int code;

  static InfoSource fromCode(int code) =>
      values.firstWhere((value) => value.code == code, orElse: () => unknown);
}

/// The controller API a controller is read through.
enum ControllerApi {
  unknown(0, 'unknown'),
  iohid(1, 'IOHID'),
  gameController(2, 'GameController'),
  xinput(3, 'XInput'),
  directInput(4, 'DirectInput'),
  android(5, 'Android'),
  webHid(6, 'WebHID'),
  webGamepad(7, 'Gamepad API'),
  hidRaw(8, 'hidraw'),
  evdev(9, 'evdev');

  const ControllerApi(this.code, this.label);
  final int code;
  final String label;

  static ControllerApi fromCode(int code) =>
      values.firstWhere((value) => value.code == code, orElse: () => unknown);
}

/// The kind of a controller element.
enum ElementKind {
  unknown(0),
  button(1),
  axis(2),
  hat(3),
  trigger(4);

  const ElementKind(this.code);
  final int code;

  static ElementKind fromCode(int code) =>
      values.firstWhere((value) => value.code == code, orElse: () => unknown);
}

/// Where a controller's mapping comes from.
enum MappingSource {
  /// Unmapped: elements report unknown inputs.
  none(0),

  /// Added by the application.
  application(1),

  /// FreeStick's built-in mapping.
  builtIn(2),

  /// The platform's own mapping (GameController, XInput, Android, the
  /// browser's standard gamepad layout).
  platform(3),

  /// A C++ mapping provider registered with FreeStick.
  provider(4),

  /// The community list of controllers (SDL_GameControllerDB). Not checked
  /// by FreeStick.
  community(5),

  /// Made from the controller's own description: only the controls it makes
  /// clear, such as a hat switch or a Start button. The others stay unmapped.
  automatic(6);

  const MappingSource(this.code);
  final int code;

  static MappingSource fromCode(int code) =>
      values.firstWhere((value) => value.code == code, orElse: () => none);
}

/// Named controller inputs. Face buttons are named by position: [a] is the
/// bottom button on every controller.
enum ControllerInput {
  none(0),
  a(1),
  b(2),
  x(3),
  y(4),
  leftShoulder(5),
  rightShoulder(6),
  leftShoulder2(7),
  rightShoulder2(8),
  select(9),
  start(10),
  leftStickButton(11),
  rightStickButton(12),
  button12(13),
  button13(14),
  button14(15),
  button15(16),
  button16(17),
  center(18),
  button18(19),
  button19(20),
  button20(21),
  button21(22),
  button22(23),
  button23(24),
  button24(25),
  home(26),
  misc1(27),
  dpadUp(40),
  dpadDown(41),
  dpadLeft(42),
  dpadRight(43),
  leftX(60),
  leftY(61),
  rightX(62),
  rightY(63),
  x3(64),
  y3(65),
  leftTrigger(80),
  rightTrigger(81),
  unknownButton(100),
  unknownAxis(101),
  unknownDpad(102),
  unknown(103),

  /// Range mappings only: one axis for both triggers, left toward the minimum.
  combinedTriggers(120),

  /// Range mappings only: one axis for both triggers, left toward the maximum.
  combinedTriggersReversed(121),

  /// Range mappings only: releases the input the element last pressed (a
  /// hat at rest).
  lastValueUp(122);

  const ControllerInput(this.code);
  final int code;

  static ControllerInput fromCode(int code) =>
      values.firstWhere((value) => value.code == code, orElse: () => unknown);

  bool get isButton => (code >= 1 && code <= 27) || this == unknownButton;
  bool get isDpad => (code >= 40 && code <= 43) || this == unknownDpad;
  bool get isAxis => (code >= 60 && code <= 65) || this == unknownAxis;
  bool get isTrigger => code == 80 || code == 81;
}

/// Whether an input was pressed, released or moved.
enum InputAction {
  released(0),
  pressed(1),
  changed(2);

  const InputAction(this.code);
  final int code;

  static InputAction fromCode(int code) =>
      values.firstWhere((value) => value.code == code, orElse: () => changed);
}

/// The clock of a source time. Only times on the same clock compare.
enum SourceClock {
  unknown(0),

  /// mach_absolute_time; stops while the system sleeps.
  appleMachAbsolute(1),

  /// GameController's lastEventTimestamp.
  appleGameController(2),

  /// CLOCK_MONOTONIC.
  androidMonotonic(3),

  /// The page's performance.now().
  browserPerformance(4);

  const SourceClock(this.code);
  final int code;

  static SourceClock fromCode(int code) =>
      values.firstWhere((value) => value.code == code, orElse: () => unknown);
}

/// When the platform received an input, where the backend knows it.
class SourceTime {
  const SourceTime({
    required this.nanoseconds,
    required this.clock,
    required this.polled,
    required this.resolutionNanoseconds,
  });

  /// Nanoseconds on [clock]. Not wall-clock time.
  final int nanoseconds;
  final SourceClock clock;

  /// True when FreeStick polled the value; false when the operating system
  /// or browser reported when it received it.
  final bool polled;

  /// The smallest step of the clock; 0 when not known.
  final int resolutionNanoseconds;
}

/// What rumble a controller supports.
class VibrationSupport {
  const VibrationSupport(this.flags);

  /// FREESTICK_VIBRATION_* flags.
  final int flags;

  /// Strengths can be set.
  bool get strength => flags & 1 != 0;

  /// The weak and strong motors can be set separately.
  bool get separateMotors => flags & 2 != 0;

  /// The duration can be set.
  bool get duration => flags & 4 != 0;

  /// A rumble can be stopped early.
  bool get stop => flags & 8 != 0;

  bool get any => flags != 0;
}
