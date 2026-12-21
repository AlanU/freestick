# Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
"""Values that FreeStick reports.

Every enumeration keeps the C API's numbering (bindings/c/include/freestick_c.h).
A value from a newer library that this package does not know arrives as the
enumeration's ``UNKNOWN`` member (or the one its documentation names).
"""

from enum import IntEnum, IntFlag


class _Code(IntEnum):
    @classmethod
    def _missing_(cls, value):
        return cls.UNKNOWN if isinstance(value, int) else None


class Status(_Code):
    """Why a FreeStick call failed (:attr:`FreeStickError.status`)."""

    OK = 0
    INVALID_ARGUMENT = 1
    NOT_FOUND = 2  #: no such controller (it may have disconnected)
    BUFFER_TOO_SMALL = 3
    UNSUPPORTED = 4  #: the platform or controller cannot do it
    VERSION_MISMATCH = 5  #: the library has another major version of the C API
    WRONG_THREAD = 6  #: called from another thread than the one that opened FreeStick
    OUT_OF_MEMORY = 7
    INTERNAL = 8
    UNAVAILABLE = 100  #: the FreeStick library could not be loaded
    UNKNOWN = -1


class InfoSource(_Code):
    """Where a piece of information comes from."""

    UNKNOWN = 0  #: not reported
    DEVICE = 1  #: the controller itself, for example its HID descriptor
    PLATFORM = 2  #: the platform API, which may process or rename it
    MAPPING = 3  #: a FreeStick mapping
    OBSERVED = 4  #: seen at run time
    SUBSTITUTE = 5  #: a stand-in value where the platform gives none


class ControllerApi(_Code):
    """The controller API a controller is read through."""

    UNKNOWN = 0
    IOHID = 1
    GAME_CONTROLLER = 2
    XINPUT = 3
    DIRECTINPUT = 4
    ANDROID = 5
    WEBHID = 6
    WEB_GAMEPAD = 7
    HIDRAW = 8
    EVDEV = 9


class ElementKind(_Code):
    """The kind of a controller element."""

    UNKNOWN = 0
    BUTTON = 1
    AXIS = 2
    HAT = 3
    TRIGGER = 4


class MappingSource(_Code):
    """Where a controller's mapping comes from."""

    UNKNOWN = -1  #: a source this package does not know
    NONE = 0  #: unmapped: elements report unknown inputs
    APPLICATION = 1  #: added by the application
    BUILT_IN = 2  #: FreeStick's built-in mapping
    PLATFORM = 3  #: the platform's own (GameController, XInput)
    PROVIDER = 4  #: a C++ mapping provider registered with FreeStick
    COMMUNITY = 5  #: the community list (SDL_GameControllerDB); not checked by FreeStick
    AUTOMATIC = 6  #: from the controller's own description: only the controls it makes clear


class ControllerInput(_Code):
    """Named controller inputs.

    Face buttons are named by position: :attr:`A` is the bottom button on
    every controller.
    """

    NONE = 0
    A = 1
    B = 2
    X = 3
    Y = 4
    LEFT_SHOULDER = 5
    RIGHT_SHOULDER = 6
    LEFT_SHOULDER2 = 7  #: digital left trigger
    RIGHT_SHOULDER2 = 8  #: digital right trigger
    SELECT = 9
    START = 10
    LEFT_STICK_BUTTON = 11
    RIGHT_STICK_BUTTON = 12
    BUTTON12 = 13
    BUTTON13 = 14
    BUTTON14 = 15
    BUTTON15 = 16
    BUTTON16 = 17
    CENTER = 18  #: Xbox button, PS button
    BUTTON18 = 19
    BUTTON19 = 20
    BUTTON20 = 21
    BUTTON21 = 22
    BUTTON22 = 23
    BUTTON23 = 24
    BUTTON24 = 25
    HOME = 26
    MISC1 = 27  #: the extra button below the centre (Share, microphone)
    DPAD_UP = 40
    DPAD_DOWN = 41
    DPAD_LEFT = 42
    DPAD_RIGHT = 43
    LEFT_X = 60
    LEFT_Y = 61
    RIGHT_X = 62
    RIGHT_Y = 63
    X3 = 64
    Y3 = 65
    LEFT_TRIGGER = 80  #: analog
    RIGHT_TRIGGER = 81  #: analog
    UNKNOWN_BUTTON = 100
    UNKNOWN_AXIS = 101
    UNKNOWN_DPAD = 102
    UNKNOWN = 103
    COMBINED_TRIGGERS = 120  #: range mappings only: one axis, left toward the minimum
    COMBINED_TRIGGERS_REVERSED = 121  #: range mappings only: left toward the maximum
    LAST_VALUE_UP = 122  #: range mappings only: releases the input last pressed (a hat at rest)

    @property
    def is_button(self) -> bool:
        return 1 <= self <= 27 or self is ControllerInput.UNKNOWN_BUTTON

    @property
    def is_dpad(self) -> bool:
        return 40 <= self <= 43 or self is ControllerInput.UNKNOWN_DPAD

    @property
    def is_axis(self) -> bool:
        return 60 <= self <= 65 or self is ControllerInput.UNKNOWN_AXIS

    @property
    def is_trigger(self) -> bool:
        return self in (ControllerInput.LEFT_TRIGGER, ControllerInput.RIGHT_TRIGGER)


class InputAction(_Code):
    """Whether an input was pressed, released or moved."""

    RELEASED = 0
    PRESSED = 1
    CHANGED = 2
    UNKNOWN = -1


class SourceClock(_Code):
    """The clock of a source time. Only times on the same clock compare."""

    UNKNOWN = 0
    APPLE_MACH_ABSOLUTE = 1  #: stops while the system sleeps
    APPLE_GAME_CONTROLLER = 2  #: GameController's lastEventTimestamp
    ANDROID_MONOTONIC = 3
    BROWSER_PERFORMANCE = 4


class VibrationSupport(IntFlag):
    """What rumble a controller supports; false when none."""

    STRENGTH = 1  #: strengths can be set
    SEPARATE_MOTORS = 2  #: the weak and strong motors separately
    DURATION = 4  #: the duration can be set
    STOP = 8  #: a rumble can be stopped early
