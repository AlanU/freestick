# Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
"""Values and layouts; needs no library."""

import ctypes
import unittest

import freestick
from freestick import ControllerApi, ControllerInput, InputAction, MappingSource, Status, VibrationSupport, _native


class TypesTest(unittest.TestCase):
    def test_struct_sizes_match_the_c_api(self):
        # The same sizes as the static assertions in bindings/c/tests.
        sizes = {_native.Options: 20, _native.Event: 88, _native.DeviceInfo: 88, _native.ElementInfo: 80,
                 _native.InputState: 32}
        for struct, size in sizes.items():
            self.assertEqual(ctypes.sizeof(struct), size, struct.__name__)
        self.assertEqual((_native.Event.type.offset, _native.Event.value.offset, _native.Event.connection.offset),
                         (24, 44, 84))

    def test_unknown_codes(self):
        self.assertIs(ControllerInput(999), ControllerInput.UNKNOWN)
        self.assertIs(ControllerApi(999), ControllerApi.UNKNOWN)
        self.assertIs(InputAction(999), InputAction.UNKNOWN)
        self.assertIs(MappingSource(0), MappingSource.NONE)
        self.assertIs(MappingSource(999), MappingSource.UNKNOWN)
        self.assertIs(Status(999), Status.UNKNOWN)
        with self.assertRaises(ValueError):
            ControllerInput("a")

    def test_input_groups(self):
        self.assertTrue(ControllerInput.A.is_button)
        self.assertTrue(ControllerInput.DPAD_UP.is_dpad)
        self.assertTrue(ControllerInput.LEFT_X.is_axis)
        self.assertTrue(ControllerInput.RIGHT_TRIGGER.is_trigger)
        self.assertFalse(ControllerInput.UNKNOWN.is_button)

    def test_vibration_flags(self):
        self.assertFalse(VibrationSupport(0))
        self.assertIn(VibrationSupport.STOP, VibrationSupport(9))
        self.assertEqual(int(VibrationSupport(64)), 64)  # a flag a newer library adds

    def test_everything_exported_exists(self):
        for name in freestick.__all__:
            self.assertTrue(hasattr(freestick, name), name)


if __name__ == "__main__":
    unittest.main()
