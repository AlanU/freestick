# Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).

import ctypes
import math
import threading
import time
import warnings
from ctypes import byref, c_int32, c_uint32, c_void_p, create_string_buffer, sizeof
from types import TracebackType

from . import _native
from ._models import (ControllerConnected, ControllerDisconnected, ControllerEvent, ControllerInfo, ElementInfo,
                      EventsLost, FreeStickError, InputChanged, InputState, RawInput, SourceTime)
from ._types import (ControllerApi, ControllerInput, ElementKind, InfoSource, InputAction, MappingSource,
                     SourceClock, Status, VibrationSupport)

_CONNECTED, _DISCONNECTED, _BUTTON_DOWN, _BUTTON_UP, _MOVE, _UNKNOWN_INPUT, _RAW_INPUT, _OVERFLOW = range(1, 9)
# Waits are cut into pieces of this length so that Ctrl+C works.
_WAIT_SLICE = 0.1


def core_version() -> str:
    """The version of the FreeStick library, for example "1.1.0"."""
    return _native.library().freestick_core_version().decode()


def api_version() -> str:
    """The C API version of the FreeStick library, for example "1.0.0"."""
    return _native.version_text(_native.library().freestick_api_version())


def now_nanoseconds() -> int:
    """The clock of :attr:`ControllerEvent.observed_nanoseconds`."""
    return _native.library().freestick_now_ns()


class FreeStick:
    """The game controllers connected to this computer.

    Use it as a context manager, or call :meth:`close`::

        with FreeStick() as freestick:
            while running:
                freestick.update()              # once per frame
                for event in freestick.read_events():
                    ...

    Programs without a loop of their own call :meth:`wait` in place of
    :meth:`update`.

    FreeStick belongs to the thread that opened it, which must be the main
    thread on macOS; calls from another thread raise :class:`FreeStickError`
    with :attr:`Status.WRONG_THREAD`.

    :param event_capacity: events kept between reads; when more arrive, the
        rest are counted and reported by :class:`EventsLost`.
    :param raw_input: queue :class:`RawInput` events from the start.
    :param community_mappings: use the community list for controllers that
        neither FreeStick nor the platform knows (:meth:`load_community_mappings`).
    :param automatic_mappings: for controllers on no list, map the controls
        their own description makes clear.
    """

    def __init__(self, *, event_capacity: int = 1024, raw_input: bool = False, community_mappings: bool = True,
                 automatic_mappings: bool = True) -> None:
        self._context = c_void_p()  # before anything can raise, for __del__
        if event_capacity < 1:
            raise ValueError("event_capacity must be at least 1")
        self._c = self._load()
        options = _native.Options(
            struct_size=sizeof(_native.Options), api_version=_native.API_VERSION, event_capacity=event_capacity,
            raw_input=raw_input, disabled_fallbacks=(0 if community_mappings else 1) | (0 if automatic_mappings else 2))
        status = self._create(byref(options), byref(self._context))
        if status != Status.OK:
            raise FreeStickError(status, f"FreeStick could not start: {self._status_name(status)}")
        self._thread = threading.get_ident()
        self._count = c_uint32()
        self._events = (_native.Event * 0)()

    # Replaced by the tests, which drive test controllers.
    def _load(self) -> ctypes.CDLL:
        return _native.library()

    def _create(self, options, context) -> int:
        return self._c.freestick_create(options, context)

    def __enter__(self) -> "FreeStick":
        return self

    def __exit__(self, kind: type[BaseException] | None, error: BaseException | None,
                 traceback: TracebackType | None) -> None:
        self.close()

    def __del__(self) -> None:
        if getattr(self, "_context", None):
            warnings.warn("FreeStick was not closed", ResourceWarning, source=self)
            if threading.get_ident() == self._thread:
                self.close()

    @property
    def closed(self) -> bool:
        return not self._context

    def close(self) -> None:
        """Stops FreeStick. The object cannot be used afterwards.

        Like every call, it must come from the thread that opened FreeStick.
        """
        if not self._context:
            return
        if threading.get_ident() != self._thread:
            raise FreeStickError(Status.WRONG_THREAD, "close FreeStick on the thread that opened it")
        context, self._context = self._context, c_void_p()
        self._c.freestick_destroy(context)

    def update(self) -> None:
        """Reads new input from backends that poll and queues events."""
        self._check(self._c.freestick_update(self._live()))

    def wait(self, timeout: float | None = None) -> bool:
        """Updates until events are waiting or ``timeout`` seconds have passed.

        Returns whether events are waiting. None waits without a limit. For
        programs without an event loop of their own: on macOS controller input
        arrives through the main run loop, which this runs meanwhile. Programs
        with a window or a game loop call :meth:`update` instead.
        """
        end = math.inf if timeout is None else time.monotonic() + timeout
        while True:
            left = max(0.0, min(end - time.monotonic(), _WAIT_SLICE))
            self._check(self._c.freestick_wait(self._live(), math.ceil(left * 1000), byref(self._count)))
            if self._count.value:
                return True
            if time.monotonic() >= end:
                return False

    def read_events(self, maximum: int = 256) -> list[ControllerEvent]:
        """Removes and returns up to ``maximum`` queued events, oldest first."""
        context = self._live()
        if maximum < 1:
            return []
        if len(self._events) < maximum:
            self._events = (_native.Event * maximum)()
        self._check(self._c.freestick_read_events(context, self._events, maximum, sizeof(_native.Event),
                                                  byref(self._count)))
        events = [_event(self._events[index]) for index in range(self._count.value)]
        return [event for event in events if event is not None]

    def set_raw_input(self, enabled: bool) -> None:
        """Queue :class:`RawInput` events or stop. Off costs nothing."""
        self._check(self._c.freestick_set_raw_input(self._live(), bool(enabled)))

    @property
    def device_ids(self) -> list[int]:
        """The IDs of the connected controllers, ascending."""
        return self._read(c_uint32, 8, self._c.freestick_get_device_ids) or []

    def controller(self, device_id: int) -> ControllerInfo | None:
        """What FreeStick knows about a controller; None when it is not connected."""
        info = _native.DeviceInfo(struct_size=sizeof(_native.DeviceInfo))
        status = self._c.freestick_get_device_info(self._live(), _u32(device_id), byref(info))
        if status == Status.NOT_FOUND:
            return None
        self._check(status)
        inputs = self._read(c_int32, 64, self._c.freestick_get_device_inputs, device_id)
        return ControllerInfo(
            id=info.device_id,
            connection=info.connection,
            name=self._name(device_id, 0),
            vendor_name=self._name(device_id, 1),
            product_name=self._name(device_id, 2),
            api=ControllerApi(info.api),
            vendor_id=info.vendor_id,
            product_id=info.product_id,
            vendor_id_source=InfoSource(info.vendor_id_source),
            product_id_source=InfoSource(info.product_id_source),
            vendor_name_source=InfoSource(info.vendor_name_source),
            product_name_source=InfoSource(info.product_name_source),
            element_count=info.element_count,
            button_count=info.button_count,
            axis_count=info.axis_count,
            hat_count=info.hat_count,
            trigger_count=info.trigger_count,
            unknown_element_count=info.unknown_count,
            elements_source=InfoSource(info.elements_source),
            inputs=tuple(ControllerInput(code) for code in inputs or ()),
            mapping_source=MappingSource(info.mapping_source),
            raw_value_source=InfoSource(info.raw_value_source),
            force_feedback=info.force_feedback != 0,
            vibration=VibrationSupport(info.vibration),
        )

    def elements(self, device_id: int) -> list[ElementInfo]:
        """The controller's elements, by ID; empty when it is not connected."""
        elements = self._read(_native.ElementInfo, 32, self._c.freestick_get_elements, device_id, sized=True)
        return [ElementInfo(
            id=element.element_id,
            label=self._label(element.usage_page, element.usage) if element.usage_source else "",
            kind=ElementKind(element.kind),
            kind_source=InfoSource(element.kind_source),
            minimum=element.minimum,
            maximum=element.maximum,
            range_source=InfoSource(element.range_source),
            usage_page=element.usage_page,
            usage=element.usage,
            usage_source=InfoSource(element.usage_source),
            mapping_source=MappingSource(element.mapping_source),
            has_reported_value=element.has_reported_value != 0,
            inputs=tuple(ControllerInput(code) for code in
                         element.inputs[:min(element.input_count, _native.ELEMENT_MAX_INPUTS)]),
        ) for element in elements or ()]

    def input_states(self, device_id: int) -> dict[ControllerInput, InputState]:
        """The current state of each named input of a controller.

        The inputs :attr:`ControllerInfo.inputs` lists and any other mapped
        input that has reported, in input order; elements without a mapping
        are not included. Empty when the controller is not connected.

        The states include events not read yet and events lost to an overflow,
        so after :class:`EventsLost` read them again and skip queued events
        whose sequence is not later than :attr:`InputState.sequence`.
        """
        states = self._read(_native.InputState, 64, self._c.freestick_get_input_states, device_id, sized=True)
        return {ControllerInput(state.input): InputState(
            input=ControllerInput(state.input),
            action=InputAction(state.action),
            value=state.value,
            element_id=state.element_id,
            sequence=state.sequence,
            observed_nanoseconds=state.observed_ns,
        ) for state in states or ()}

    def add_button_mapping(self, vendor_id: int, product_id: int, element_id: int, input: ControllerInput) -> None:
        """Maps a two-state element (a button) of every controller with these IDs.

        Replaces the element's mapping. Mappings apply to backends that use
        FreeStick's mapping tables (IOHID, DirectInput).
        """
        self._check(self._c.freestick_add_button_mapping(
            self._live(), _u32(vendor_id), _u32(product_id), _u32(element_id), _i32(input)))

    def add_range_mapping(self, vendor_id: int, product_id: int, element_id: int, minimum: int, maximum: int,
                          input: ControllerInput, action: InputAction = InputAction.CHANGED) -> None:
        """Maps the values minimum..maximum of an element.

        An axis or trigger (:attr:`InputAction.CHANGED`), or a hat position
        (:attr:`InputAction.PRESSED`).
        """
        self._check(self._c.freestick_add_range_mapping(
            self._live(), _u32(vendor_id), _u32(product_id), _u32(element_id), _i32(minimum), _i32(maximum),
            _i32(input), _u32(action)))

    def remove_mappings(self, vendor_id: int, product_id: int) -> None:
        """Removes every mapping of a vendor and product ID, built-in ones included."""
        self._check(self._c.freestick_remove_mappings(self._live(), _u32(vendor_id), _u32(product_id)))

    def mapping_source(self, vendor_id: int, product_id: int) -> MappingSource:
        """Where the mapping of a vendor and product ID comes from."""
        self._check(self._c.freestick_get_mapping_source(self._live(), _u32(vendor_id), _u32(product_id),
                                                         byref(self._count)))
        return MappingSource(self._count.value)

    def load_community_mappings(self, text: str) -> int:
        """Uses another copy of the community list in place of the bundled one.

        ``text`` is the contents of gamecontrollerdb.txt from
        https://github.com/mdqinc/SDL_GameControllerDB, for example a newer one
        the program downloaded. FreeStick does not download anything itself and
        does not keep the list for the next run. Connected controllers follow
        straight away.

        Returns how many controllers the list has. Raises
        :class:`FreeStickError` with :attr:`Status.INVALID_ARGUMENT`, keeping
        the current list, when there is nothing in it FreeStick can use.
        """
        data = text.encode()
        self._check(self._c.freestick_load_community_mappings(self._live(), data, len(data), byref(self._count)))
        return self._count.value

    def rumble(self, device_id: int) -> None:
        """Plays the controller's default rumble."""
        self._check(self._c.freestick_rumble(self._live(), _u32(device_id)))

    def vibrate(self, device_id: int, weak: float, strong: float, duration: float) -> None:
        """Rumbles the weak (high-frequency) and strong (low-frequency) motors.

        Strengths are 0 to 1, ``duration`` is in seconds (see
        :attr:`ControllerInfo.vibration`). Raises :class:`FreeStickError` with
        :attr:`Status.UNSUPPORTED` when the controller cannot.
        """
        self._check(self._c.freestick_vibrate(self._live(), _u32(device_id), weak, strong,
                                              _u32(round(duration * 1000))))

    def stop_vibration(self, device_id: int) -> None:
        """Stops a rumble, where :attr:`VibrationSupport.STOP`."""
        self._check(self._c.freestick_stop_vibration(self._live(), _u32(device_id)))

    def _live(self) -> c_void_p:
        if not self._context:
            raise ValueError("FreeStick is closed")
        return self._context

    def _status_name(self, status: int) -> str:
        return self._c.freestick_status_name(status).decode()

    def _check(self, status: int) -> None:
        if status != Status.OK:
            message = self._c.freestick_last_error(self._live()).decode("utf-8", "replace")
            raise FreeStickError(status, message or self._status_name(status))

    def _read(self, item, capacity: int, function, device_id: int | None = None, sized: bool = False) -> list | None:
        """Reads an array, growing the buffer while the C API says it is too
        small. None when the controller is not connected."""
        arguments = [self._live()] + ([] if device_id is None else [_u32(device_id)])
        while True:
            buffer = (item * capacity)()
            size = [sizeof(item)] if sized else []
            status = function(*arguments, buffer, capacity, *size, byref(self._count))
            if status == Status.NOT_FOUND:
                return None
            if status != Status.BUFFER_TOO_SMALL:
                self._check(status)
                return buffer[:self._count.value]
            capacity = self._count.value

    def _text(self, function, *arguments) -> str:
        capacity = 256
        while True:
            buffer = create_string_buffer(capacity)
            status = function(*arguments, buffer, capacity, byref(self._count))
            if status != Status.BUFFER_TOO_SMALL:
                self._check(status)
                return buffer.value.decode("utf-8", "replace")
            capacity = self._count.value + 1

    def _name(self, device_id: int, which: int) -> str:
        return self._text(self._c.freestick_get_device_name, self._live(), device_id, which)

    def _label(self, usage_page: int, usage: int) -> str:
        return self._text(self._c.freestick_element_label, usage_page, usage)


# ctypes cuts integers to size without a word; a wrong ID must not become
# another controller's.
def _u32(value: int) -> int:
    if not 0 <= value <= 0xffffffff:
        raise ValueError(f"{value} is out of range")
    return value


def _i32(value: int) -> int:
    if not -0x80000000 <= value <= 0x7fffffff:
        raise ValueError(f"{value} is out of range")
    return value


def _event(event: _native.Event) -> ControllerEvent | None:
    common = dict(sequence=event.sequence, device_id=event.device_id, connection=event.connection,
                  observed_nanoseconds=event.observed_ns)
    kind = event.type
    if kind in (_BUTTON_DOWN, _BUTTON_UP, _MOVE, _UNKNOWN_INPUT):
        return InputChanged(
            **common, input=ControllerInput(event.input), action=InputAction(event.action), value=event.value,
            previous_value=event.previous_value, element_id=event.element_id, mapped=kind != _UNKNOWN_INPUT,
            source_time=_source_time(event))
    if kind == _RAW_INPUT:
        return RawInput(
            **common, element_id=event.element_id, value=event.raw_value, minimum=event.raw_minimum,
            maximum=event.raw_maximum, value_source=InfoSource(event.raw_value_source),
            source_time=_source_time(event))
    if kind == _CONNECTED:
        return ControllerConnected(**common)
    if kind == _DISCONNECTED:
        return ControllerDisconnected(**common)
    if kind == _OVERFLOW:
        return EventsLost(**common, count=event.lost_count)
    return None  # a kind of event this package does not know


def _source_time(event: _native.Event) -> SourceTime | None:
    if event.source_time == 0:
        return None
    return SourceTime(nanoseconds=event.source_time_ns, clock=SourceClock(event.source_clock),
                      polled=event.source_time == 2, resolution_nanoseconds=event.source_resolution_ns)
