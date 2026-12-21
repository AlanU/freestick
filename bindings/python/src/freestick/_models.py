# Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
"""What FreeStick reports: events, controllers, elements and input states."""

from dataclasses import dataclass

from ._types import (ControllerApi, ControllerInput, ElementKind, InfoSource, InputAction, MappingSource,
                     SourceClock, Status, VibrationSupport)


class FreeStickError(Exception):
    """A FreeStick call failed; :attr:`status` says why."""

    def __init__(self, status: int, message: str) -> None:
        super().__init__(message)
        self.status = Status(status)


@dataclass(frozen=True, slots=True)
class SourceTime:
    """When the platform received an input, where the backend knows it."""

    nanoseconds: int  #: on ``clock``; not wall-clock time
    clock: SourceClock
    polled: bool  #: FreeStick polled the value; False: the operating system reported the time
    resolution_nanoseconds: int  #: the smallest step of the clock; 0 when not known


@dataclass(frozen=True, slots=True, kw_only=True)
class ControllerEvent:
    """Something FreeStick reported.

    Events arrive in order; ``sequence`` increases by one per event, lost
    events included.
    """

    sequence: int
    device_id: int  #: the controller, as in :attr:`FreeStick.device_ids`; 0 for EventsLost
    #: The controller's connection number (:attr:`ControllerInfo.connection`).
    #: A device ID can be reused after a controller disconnects, a connection
    #: number is not. 0 for EventsLost.
    connection: int
    #: When FreeStick queued the event, on the clock of :func:`now_nanoseconds`.
    observed_nanoseconds: int


@dataclass(frozen=True, slots=True, kw_only=True)
class ControllerConnected(ControllerEvent):
    """A controller connected."""


@dataclass(frozen=True, slots=True, kw_only=True)
class ControllerDisconnected(ControllerEvent):
    """A controller disconnected."""


@dataclass(frozen=True, slots=True, kw_only=True)
class InputChanged(ControllerEvent):
    """A button or D-pad press or release, or an axis or trigger move."""

    input: ControllerInput
    action: InputAction
    #: The input's value. Sticks are -1 (left, up) to 1. Triggers are 0 at rest
    #: to 1 fully pressed. Buttons are 0 when released and 1 when pressed; on
    #: Apple devices, a pressure-sensitive button reports how hard it is
    #: pressed, between 0 and 1.
    value: float
    previous_value: float
    element_id: int  #: the element that changed
    #: False for an element without a mapping (``input`` is then one of the
    #: UNKNOWN inputs).
    mapped: bool
    source_time: SourceTime | None = None

    @property
    def is_press(self) -> bool:
        return self.action is InputAction.PRESSED

    @property
    def is_release(self) -> bool:
        return self.action is InputAction.RELEASED


@dataclass(frozen=True, slots=True, kw_only=True)
class RawInput(ControllerEvent):
    """An element value before mapping and normalization.

    Reported when raw input is on (:meth:`FreeStick.set_raw_input`) and the
    backend has raw values.
    """

    element_id: int
    value: int
    minimum: int
    maximum: int
    #: DEVICE: from the controller's report; PLATFORM: a value the platform processed.
    value_source: InfoSource
    source_time: SourceTime | None = None


@dataclass(frozen=True, slots=True, kw_only=True)
class EventsLost(ControllerEvent):
    """Events were lost because they were not read in time.

    Read :attr:`FreeStick.device_ids` and :meth:`FreeStick.input_states`
    again: connections may have been lost too.
    """

    count: int


@dataclass(frozen=True, slots=True, kw_only=True)
class ControllerInfo:
    """What FreeStick knows about a connected controller, with the sources."""

    id: int
    #: New for each connection and never reused while FreeStick is open, unlike
    #: ``id``, which a platform can give to the next controller.
    connection: int
    name: str  #: the name FreeStick shows for the controller; empty when unknown
    vendor_name: str
    product_name: str
    api: ControllerApi
    vendor_id: int
    product_id: int
    vendor_id_source: InfoSource
    product_id_source: InfoSource
    vendor_name_source: InfoSource
    product_name_source: InfoSource
    element_count: int
    button_count: int
    axis_count: int
    hat_count: int
    trigger_count: int
    unknown_element_count: int  #: elements whose kind is not reported
    elements_source: InfoSource
    inputs: tuple[ControllerInput, ...]  #: the named inputs the controller has
    mapping_source: MappingSource
    raw_value_source: InfoSource  #: UNKNOWN when the backend reports no raw values
    force_feedback: bool  #: the platform reports that it can rumble the controller
    vibration: VibrationSupport

    @property
    def has_real_ids(self) -> bool:
        """Whether the vendor and product IDs are real, not stand-ins or unknown."""
        real = (InfoSource.DEVICE, InfoSource.PLATFORM)
        return self.vendor_id_source in real and self.product_id_source in real


@dataclass(frozen=True, slots=True, kw_only=True)
class ElementInfo:
    """One element (button, axis, hat or trigger) of a controller."""

    id: int
    #: The English name of the physical control, from its HID usage: "Button
    #: 3", "X axis", "Hat switch". The number is the one the controller gives
    #: the button, not where the button is. For elements without ``inputs``;
    #: empty when there is no common name.
    label: str
    kind: ElementKind
    kind_source: InfoSource
    minimum: int
    maximum: int
    range_source: InfoSource
    usage_page: int  #: the HID usage page and usage, when usage_source is not UNKNOWN
    usage: int
    usage_source: InfoSource
    mapping_source: MappingSource
    has_reported_value: bool
    inputs: tuple[ControllerInput, ...]  #: the named inputs the element is mapped to


@dataclass(frozen=True, slots=True, kw_only=True)
class InputState:
    """The current state of one named input, as its last event reported it."""

    input: ControllerInput
    action: InputAction  #: meaningful only when ``reported``
    value: float
    element_id: int
    #: The sequence of the event that last changed it; 0 when the input has not
    #: reported since FreeStick saw the controller connect. A queued event with
    #: this sequence or an earlier one is already part of the state.
    sequence: int
    observed_nanoseconds: int

    @property
    def reported(self) -> bool:
        return self.sequence != 0

    @property
    def is_pressed(self) -> bool:
        return self.reported and self.action is InputAction.PRESSED
