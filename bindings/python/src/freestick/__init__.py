# Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
"""Game controllers and joysticks for Python, through the FreeStick C++ library."""

from ._freestick import FreeStick, api_version, core_version, now_nanoseconds
from ._models import (ControllerConnected, ControllerDisconnected, ControllerEvent, ControllerInfo, ElementInfo,
                      EventsLost, FreeStickError, InputChanged, InputState, RawInput, SourceTime)
from ._types import (ControllerApi, ControllerInput, ElementKind, InfoSource, InputAction, MappingSource,
                     SourceClock, Status, VibrationSupport)

__version__ = "0.1.0"

__all__ = [
    "ControllerApi", "ControllerConnected", "ControllerDisconnected", "ControllerEvent", "ControllerInfo",
    "ControllerInput", "ElementInfo", "ElementKind", "EventsLost", "FreeStick", "FreeStickError", "InfoSource",
    "InputAction", "InputChanged", "InputState", "MappingSource", "RawInput", "SourceClock", "SourceTime",
    "Status", "VibrationSupport", "api_version", "core_version", "now_nanoseconds",
]
