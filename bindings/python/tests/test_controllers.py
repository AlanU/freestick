# Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
"""The whole API against the C API's test library, which drives test
controllers in place of real ones (bindings/c, target FreeStickCTestHooks):

    FREESTICK_C_TEST_LIBRARY=<build>/bindings-c/libfreestick_c_test_hooks.dylib \\
        python -m unittest discover -s tests

Skipped without it."""

import ctypes
import os
import threading
import time
import unittest
import warnings

import freestick
from freestick import (ControllerConnected, ControllerDisconnected, ControllerInput, ElementKind, EventsLost,
                       FreeStick, FreeStickError, InfoSource, InputAction, InputChanged, MappingSource, RawInput,
                       Status, _native)

LIBRARY = os.environ.get("FREESTICK_C_TEST_LIBRARY")
LOGITECH, F310 = 0x046d, 0xc21d  # F310 in XInput mode, which FreeStick maps
UNKNOWN_VENDOR, UNKNOWN_PRODUCT = 0xf5f5, 0x0101
BUTTON1, BUTTON12, Z_AXIS, X_AXIS = 0x00090001, 0x0009000c, 0x00010032, 0x00010030


@unittest.skipUnless(LIBRARY, "FREESTICK_C_TEST_LIBRARY is not set")
class ControllersTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.hooks = hooks = _native.load(LIBRARY)
        hooks.freestick_test_create.argtypes = hooks.freestick_create.argtypes
        hooks.freestick_test_connect.restype = ctypes.c_uint32

        class TestFreeStick(FreeStick):
            def _load(self):
                return hooks

            def _create(self, options, context):
                return hooks.freestick_test_create(options, context)
        cls.open = TestFreeStick

    def setUp(self):
        self.connected = []
        self.freestick = self.open(event_capacity=64)

    def tearDown(self):
        for device_id in self.connected:
            self.hooks.freestick_test_disconnect(device_id)
        self.freestick.close()

    def plug(self, vendor=LOGITECH, product=F310):
        device_id = self.hooks.freestick_test_connect(vendor, product)
        self.connected.append(device_id)
        return device_id

    def send(self, device_id, element_id, value):
        self.assertEqual(self.hooks.freestick_test_send(device_id, element_id, value), 1)

    def test_connection_and_input(self):
        device_id = self.plug()
        self.freestick.update()
        self.assertEqual(self.freestick.device_ids, [device_id])
        (event,) = self.freestick.read_events()
        self.assertIsInstance(event, ControllerConnected)
        self.assertEqual(event.device_id, device_id)
        self.assertEqual(event.connection, self.freestick.controller(device_id).connection)

        self.send(device_id, BUTTON1, 1)
        self.send(device_id, BUTTON1, 0)
        press, release = self.freestick.read_events()
        self.assertIsInstance(press, InputChanged)
        self.assertTrue(press.is_press and press.mapped and press.input.is_button)
        self.assertEqual((press.value, press.element_id, press.sequence), (1.0, BUTTON1, 2))
        self.assertTrue(release.is_release)

        # A released button, a pressed and a resting trigger.
        self.send(device_id, Z_AXIS, 255)
        self.send(device_id, Z_AXIS, 0)
        self.assertEqual([release.value] + [e.value for e in self.freestick.read_events()], [0.0, 1.0, 0.0])

        self.hooks.freestick_test_disconnect(self.connected.pop())
        (event,) = self.freestick.read_events()
        self.assertIsInstance(event, ControllerDisconnected)
        self.assertEqual(self.freestick.device_ids, [])

    def test_reads_in_parts(self):
        device_id = self.plug()
        for value in (1, 0, 1, 0):
            self.send(device_id, BUTTON1, value)
        self.assertEqual(self.freestick.read_events(0), [])
        self.assertEqual([event.sequence for event in self.freestick.read_events(2)], [1, 2])
        self.assertEqual([event.sequence for event in self.freestick.read_events()], [3, 4, 5])
        self.assertEqual(self.freestick.read_events(), [])

    def test_wait(self):
        start = time.monotonic()
        self.assertFalse(self.freestick.wait(0.15))
        self.assertGreaterEqual(time.monotonic() - start, 0.15)
        self.assertFalse(self.freestick.wait(0))
        self.plug()
        self.assertTrue(self.freestick.wait())
        self.assertEqual(len(self.freestick.read_events()), 1)

    def test_events_lost_and_states(self):
        self.freestick.close()
        self.freestick = self.open(event_capacity=2)
        device_id = self.plug()
        for value in (1, 0, 1):
            self.send(device_id, BUTTON1, value)
        events = self.freestick.read_events()
        self.assertIsInstance(events[-1], EventsLost)
        self.assertEqual((events[-1].count, events[-1].device_id), (2, 0))
        mapped = events[1].input
        state = self.freestick.input_states(device_id)[mapped]
        self.assertTrue(state.reported and state.is_pressed)
        self.assertEqual((state.sequence, state.element_id), (4, BUTTON1))
        unused = [s for s in self.freestick.input_states(device_id).values() if not s.reported]
        self.assertFalse(any(s.is_pressed for s in unused))

    def test_raw_input(self):
        device_id = self.plug()
        self.freestick.read_events()
        self.freestick.set_raw_input(True)
        self.send(device_id, Z_AXIS, 255)
        raw = [event for event in self.freestick.read_events() if isinstance(event, RawInput)]
        self.assertEqual([(e.element_id, e.value, e.minimum, e.maximum) for e in raw], [(Z_AXIS, 255, 0, 255)])
        self.freestick.set_raw_input(False)
        self.send(device_id, Z_AXIS, 0)
        self.assertFalse([event for event in self.freestick.read_events() if isinstance(event, RawInput)])

    def test_controller_and_elements(self):
        device_id = self.plug()
        info = self.freestick.controller(device_id)
        self.assertEqual((info.id, info.vendor_id, info.product_id), (device_id, LOGITECH, F310))
        self.assertTrue(info.has_real_ids)
        self.assertEqual((info.element_count, info.mapping_source), (4, MappingSource.BUILT_IN))
        self.assertEqual(list(info.inputs), sorted(info.inputs))
        self.assertIsInstance(info.name, str)
        elements = {element.id: element for element in self.freestick.elements(device_id)}
        self.assertEqual(sorted(elements), sorted([BUTTON1, BUTTON12, Z_AXIS, X_AXIS]))
        self.assertEqual((elements[X_AXIS].minimum, elements[X_AXIS].maximum), (-32768, 32767))
        self.assertEqual((elements[BUTTON1].label, elements[X_AXIS].label), ("Button 1", "X axis"))
        self.assertIs(elements[BUTTON1].kind_source.__class__, InfoSource)
        self.assertIs(elements[BUTTON1].kind.__class__, ElementKind)

    def test_not_connected(self):
        self.assertIsNone(self.freestick.controller(12345))
        self.assertEqual(self.freestick.elements(12345), [])
        self.assertEqual(self.freestick.input_states(12345), {})
        with self.assertRaises(FreeStickError) as caught:
            self.freestick.vibrate(12345, 0.5, 0.5, 1)
        self.assertIs(caught.exception.status, Status.NOT_FOUND)

    def test_mappings(self):
        device_id = self.plug(UNKNOWN_VENDOR, UNKNOWN_PRODUCT)
        ids = (UNKNOWN_VENDOR, UNKNOWN_PRODUCT)
        self.assertIs(self.freestick.mapping_source(*ids), MappingSource.NONE)
        self.send(device_id, BUTTON1, 1)
        self.assertFalse(self.freestick.read_events()[-1].mapped)
        self.freestick.add_button_mapping(*ids, BUTTON12, ControllerInput.START)
        self.freestick.add_range_mapping(*ids, X_AXIS, -32768, 32767, ControllerInput.LEFT_X)
        self.assertIs(self.freestick.mapping_source(*ids), MappingSource.APPLICATION)
        self.send(device_id, BUTTON12, 1)
        event = self.freestick.read_events()[-1]
        self.assertEqual((event.input, event.action, event.mapped), (ControllerInput.START, InputAction.PRESSED, True))
        self.freestick.remove_mappings(*ids)
        self.assertIs(self.freestick.mapping_source(*ids), MappingSource.NONE)

    def test_community_mappings(self):
        ids = (UNKNOWN_VENDOR, UNKNOWN_PRODUCT)
        self.plug(*ids)
        # A name outside ASCII: the length counts bytes.
        line = "03000000f5f500000101000000010000,Manette éàü,a:b1,b:b0,leftx:a0,lefttrigger:a1,platform:Mac OS X,\n"
        self.assertEqual(self.freestick.load_community_mappings(line), 1)
        self.assertIs(self.freestick.mapping_source(*ids), MappingSource.COMMUNITY)
        with self.assertRaises(FreeStickError) as caught:
            self.freestick.load_community_mappings("not a list")
        self.assertIs(caught.exception.status, Status.INVALID_ARGUMENT)
        self.assertIs(self.freestick.mapping_source(*ids), MappingSource.COMMUNITY)
        # Off in a new instance.
        self.freestick.close()
        self.freestick = self.open(community_mappings=False)
        self.assertIs(self.freestick.mapping_source(*ids), MappingSource.NONE)
        # Leave the library's shared test manager as it was found.
        self.freestick.close()
        self.freestick = self.open()
        self.freestick.load_community_mappings(line.replace("f5f5", "f4f4"))

    def test_numbers_out_of_range(self):
        with self.assertRaises(ValueError):
            self.freestick.add_button_mapping(-1, 0, 0, ControllerInput.A)
        with self.assertRaises(ValueError):
            self.freestick.controller(1 << 32)
        with self.assertRaises(ValueError):
            self.open(event_capacity=0)

    def test_owner_thread_only(self):
        caught = []

        def other():
            for call in (self.freestick.update, self.freestick.close):
                try:
                    call()
                except FreeStickError as error:
                    caught.append(error.status)
        thread = threading.Thread(target=other)
        thread.start()
        thread.join()
        self.assertEqual(caught, [Status.WRONG_THREAD] * 2)
        self.assertFalse(self.freestick.closed)

    def test_closing(self):
        with self.open() as other:
            self.assertFalse(other.closed)
        self.assertTrue(other.closed)
        other.close()
        with self.assertRaises(ValueError):
            other.update()
        with self.assertRaises(ValueError):
            other.read_events()
        with warnings.catch_warnings(record=True) as caught:
            warnings.simplefilter("always")
            forgotten = self.open()
            del forgotten
        self.assertEqual([w.category for w in caught], [ResourceWarning])


class LibraryTest(unittest.TestCase):
    def test_missing_library(self):
        with self.assertRaises(FreeStickError) as caught:
            _native.load("no-such-library")
        self.assertIs(caught.exception.status, Status.UNAVAILABLE)

    @unittest.skipUnless(_native.library_path().exists(), "the package has no library (run from an installed wheel)")
    def test_the_package_library(self):
        # The real backends: no controller is needed.
        self.assertRegex(freestick.core_version(), r"^\d+\.\d+\.\d+")
        self.assertRegex(freestick.api_version(), r"^1\.")
        before = freestick.now_nanoseconds()
        with FreeStick() as opened:
            opened.update()
            opened.wait(0.05)
            for device_id in opened.device_ids:
                self.assertEqual(opened.controller(device_id).id, device_id)
        self.assertGreater(freestick.now_nanoseconds(), before)


if __name__ == "__main__":
    unittest.main()
