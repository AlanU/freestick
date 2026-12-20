# Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
"""The C API (bindings/c/include/freestick_c.h) through ctypes."""

import ctypes
import os
import sys
from ctypes import POINTER, Structure, c_char_p, c_float, c_int32, c_int64, c_uint32, c_uint64, c_void_p
from pathlib import Path

from ._models import FreeStickError
from ._types import Status

#: The C API version this package was written for.
API_VERSION = 0x010000
ELEMENT_MAX_INPUTS = 8


class Options(Structure):
    _fields_ = [(name, c_uint32) for name in (
        "struct_size", "api_version", "event_capacity", "raw_input", "disabled_fallbacks")]


class Event(Structure):
    _fields_ = [
        ("sequence", c_uint64), ("observed_ns", c_int64), ("source_time_ns", c_int64),
        ("type", c_uint32), ("device_id", c_uint32), ("element_id", c_uint32),
        ("input", c_int32), ("action", c_uint32), ("value", c_float), ("previous_value", c_float),
        ("raw_value", c_int32), ("raw_minimum", c_int32), ("raw_maximum", c_int32),
        ("raw_value_source", c_uint32), ("source_time", c_uint32), ("source_clock", c_uint32),
        ("source_resolution_ns", c_uint32), ("lost_count", c_uint32), ("connection", c_uint32)]


class DeviceInfo(Structure):
    _fields_ = [(name, c_uint32) for name in (
        "struct_size", "device_id", "api", "vendor_id", "product_id", "vendor_id_source", "product_id_source",
        "vendor_name_source", "product_name_source", "element_count", "button_count", "axis_count", "hat_count",
        "trigger_count", "unknown_count", "elements_source", "input_count", "mapping_source", "raw_value_source",
        "force_feedback", "vibration", "connection")]


class ElementInfo(Structure):
    _fields_ = [
        ("element_id", c_uint32), ("kind", c_uint32), ("kind_source", c_uint32),
        ("minimum", c_int32), ("maximum", c_int32), ("range_source", c_uint32),
        ("usage_page", c_uint32), ("usage", c_uint32), ("usage_source", c_uint32),
        ("mapping_source", c_uint32), ("has_reported_value", c_uint32), ("input_count", c_uint32),
        ("inputs", c_int32 * ELEMENT_MAX_INPUTS)]


class InputState(Structure):
    _fields_ = [
        ("sequence", c_uint64), ("observed_ns", c_int64), ("input", c_int32), ("action", c_uint32),
        ("value", c_float), ("element_id", c_uint32)]


_u32p = POINTER(c_uint32)
# name: (result, arguments)
_FUNCTIONS = {
    "freestick_api_version": (c_uint32, []),
    "freestick_core_version": (c_char_p, []),
    "freestick_status_name": (c_char_p, [c_int32]),
    "freestick_now_ns": (c_int64, []),
    "freestick_create": (c_int32, [POINTER(Options), POINTER(c_void_p)]),
    "freestick_destroy": (None, [c_void_p]),
    "freestick_update": (c_int32, [c_void_p]),
    "freestick_wait": (c_int32, [c_void_p, c_uint32, _u32p]),
    "freestick_last_error": (c_char_p, [c_void_p]),
    "freestick_read_events": (c_int32, [c_void_p, POINTER(Event), c_uint32, c_uint32, _u32p]),
    "freestick_set_raw_input": (c_int32, [c_void_p, c_uint32]),
    "freestick_get_device_ids": (c_int32, [c_void_p, _u32p, c_uint32, _u32p]),
    "freestick_get_device_info": (c_int32, [c_void_p, c_uint32, POINTER(DeviceInfo)]),
    "freestick_get_device_name": (c_int32, [c_void_p, c_uint32, c_uint32, c_char_p, c_uint32, _u32p]),
    "freestick_get_device_inputs": (c_int32, [c_void_p, c_uint32, POINTER(c_int32), c_uint32, _u32p]),
    "freestick_get_elements": (c_int32, [c_void_p, c_uint32, POINTER(ElementInfo), c_uint32, c_uint32, _u32p]),
    "freestick_element_label": (c_int32, [c_uint32, c_uint32, c_char_p, c_uint32, _u32p]),
    "freestick_get_input_states": (c_int32, [c_void_p, c_uint32, POINTER(InputState), c_uint32, c_uint32, _u32p]),
    "freestick_add_button_mapping": (c_int32, [c_void_p, c_uint32, c_uint32, c_uint32, c_int32]),
    "freestick_add_range_mapping": (
        c_int32, [c_void_p, c_uint32, c_uint32, c_uint32, c_int32, c_int32, c_int32, c_uint32]),
    "freestick_remove_mappings": (c_int32, [c_void_p, c_uint32, c_uint32]),
    "freestick_get_mapping_source": (c_int32, [c_void_p, c_uint32, c_uint32, _u32p]),
    "freestick_load_community_mappings": (c_int32, [c_void_p, c_char_p, c_uint32, _u32p]),
    "freestick_rumble": (c_int32, [c_void_p, c_uint32]),
    "freestick_vibrate": (c_int32, [c_void_p, c_uint32, c_float, c_float, c_uint32]),
    "freestick_stop_vibration": (c_int32, [c_void_p, c_uint32]),
}


def library_path() -> Path:
    """The library in this package, or the one FREESTICK_C_LIBRARY names (for
    a separately built library)."""
    override = os.environ.get("FREESTICK_C_LIBRARY")
    if override:
        return Path(override)
    name = {"win32": "freestick_c.dll", "darwin": "libfreestick_c.dylib"}.get(sys.platform, "libfreestick_c.so")
    return Path(__file__).resolve().parent / name


def load(path: Path) -> ctypes.CDLL:
    """Loads a C API library and declares its functions."""
    try:
        library = ctypes.CDLL(str(path))
        for name, (result, arguments) in _FUNCTIONS.items():
            function = getattr(library, name)
            function.restype = result
            function.argtypes = arguments
    except (OSError, AttributeError) as error:
        raise FreeStickError(Status.UNAVAILABLE, f"The FreeStick library could not be loaded: {error}") from error
    version = library.freestick_api_version()
    if version >> 16 != API_VERSION >> 16:
        raise FreeStickError(Status.VERSION_MISMATCH, "The FreeStick library has C API "
                             f"{version_text(version)}; this package needs {version_text(API_VERSION)}")
    return library


def version_text(version: int) -> str:
    return f"{version >> 16}.{version >> 8 & 0xff}.{version & 0xff}"


_library: ctypes.CDLL | None = None


def library() -> ctypes.CDLL:
    global _library
    if _library is None:
        _library = load(library_path())
    return _library
