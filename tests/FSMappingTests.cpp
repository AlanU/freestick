/**************************************************************************
Created by Alan Uthoff on 12/19/2026
Copyright (C) 2026

This Code is free software; you can redistribute it and/or
modify it under the terms of the zlib/libpng License as published
by the Free Software Foundation; either
version 2.1 of the License, or (at your option) any later version.
This software is provided 'as-is', without any express or implied warranty.

In no event will the authors be held liable for any damages arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute
it freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented;
you must not claim that you wrote the original software.
If you use this software in a product, an acknowledgment
in the product documentation would be appreciated but is not required.

2. Altered source versions must be plainly marked as such,
and must not be misrepresented as being the original software.

3. This notice may not be removed or altered from any source distribution.
**************************************************************************/
// FreeStick's mapping behaviour with no extensions, mapping providers or
// raw input listeners: what applications already rely on.
#include "FSTestSupport.h"

using namespace fstest;

namespace
{
    const vendorIDType vendor = 12345;
    const productIDType product = 54321;
    const idNumber testElement = 70000;
}

FS_TEST(mapping_queries_follow_changes)
{
    TestManager manager;
    manager.init();
    const idNumber id = manager.connect(vendor, product, {{testElement, 0, 100}});
    FS_CHECK(!manager.doesDeviceHaveDeviceInput(id, Trigger2));
    manager.addMapping(vendor, product, testElement, 0, 100, Trigger2, FSInputChanged);
    FS_CHECK(manager.doesDeviceHaveDeviceInput(id, Trigger2));
    FS_CHECK(manager.getMappingSource(vendor, product) == FSMappingApplication);
    manager.removeMappings(vendor, product);
    FS_CHECK(!manager.doesDeviceHaveDeviceInput(id, Trigger2));
    FS_CHECK(manager.getMappingSource(vendor, product) == FSMappingNone);

    // Each manager answers from its own mappings.
    TestManager other;
    other.init();
    const idNumber otherID = other.connect(vendor, product, {{testElement, 0, 100}});
    manager.addMapping(vendor, product, testElement, 0, 100, Trigger2, FSInputChanged);
    FS_CHECK(manager.doesDeviceHaveDeviceInput(id, Trigger2));
    FS_CHECK(!other.doesDeviceHaveDeviceInput(otherID, Trigger2));

    // Digital (button) mappings too.
    FS_CHECK(!manager.doesDeviceHaveDeviceInput(id, ButtonA));
    manager.addMapping(vendor, product, testElement, ButtonA);
    FS_CHECK(manager.doesDeviceHaveDeviceInput(id, ButtonA));
}

FS_TEST(mapping_dead_zone_follows_changes)
{
    TestManager manager;
    manager.init();
    const idNumber id = manager.connect(vendor, product, {{testElement, 0, 100}});
    FSUSBJoyStickInputElement & element = manager.element(id, testElement);
    // Created with no mapping: not an axis, no dead zone.
    FS_CHECK(!element.getNeedsDeadZone());
    // Mapped as an axis before it reports a value: a dead zone around the
    // middle, padded by 5 % of the range.
    manager.addMapping(vendor, product, testElement, 0, 100, XAxis, FSInputChanged);
    FS_CHECK(element.getNeedsDeadZone());
    FS_CHECK(element.getDeadZoneMin() == 45 && element.getDeadZoneMax() == 55);
    manager.removeMappings(vendor, product);
    FS_CHECK(!element.getNeedsDeadZone());
    // Mapped as an axis after it reported a value: around that value and the
    // middle.
    element.setValue(56);
    manager.addMapping(vendor, product, testElement, 0, 100, YAxis, FSInputChanged);
    FS_CHECK(element.getNeedsDeadZone());
    FS_CHECK(element.getDeadZoneMin() == 45 && element.getDeadZoneMax() == 61);
    manager.addMapping(vendor, product, testElement, 0, 100, XAxis, FSInputChanged);
    FS_CHECK(element.getDeadZoneMin() == 45 && element.getDeadZoneMax() == 61);
    manager.removeMappings(vendor, product);
    manager.addMapping(vendor, product, testElement, 0, 100, DPadUp, FSInputPressed);
    FS_CHECK(!element.getNeedsDeadZone());
}

FS_TEST(dead_zone_starts_in_the_middle_of_the_range)
{
    // The resting value is not known yet (it reads as the minimum): the dead
    // zone is 5 % of the range each side of the middle, for signed ranges too.
    struct { minMaxNumber min, max, deadMin, deadMax; } ranges[] = {
        {0, 255, 115, 139}, {-127, 127, -12, 12}, {-32768, 32767, -3276, 3276}};
    for (const auto & range : ranges)
    {
        TestManager manager;
        manager.init();
        manager.addMapping(vendor, product, testElement, range.min, range.max, XAxis, FSInputChanged);
        const idNumber id = manager.connect(vendor, product, {{testElement, range.min, range.max}});
        FSUSBJoyStickInputElement & element = manager.element(id, testElement);
        element.recalibrate(range.min, range.min, range.max);
        FS_CHECK(element.getDeadZoneMin() == range.deadMin && element.getDeadZoneMax() == range.deadMax);
    }
}

FS_TEST(dead_zone_covers_the_first_value_and_the_middle)
{
    // The first value may come from a stick that is already moving, so the
    // dead zone always has its whole margin around the middle (127) as well.
    struct { minMaxNumber min, max, first, deadMin, deadMax; } cases[] = {
        {0, 255, 135, 115, 147}, {0, 255, 120, 108, 139}, {0, 255, 127, 115, 139},
        // The furthest a stick rests from the middle...
        {0, 255, 145, 115, 157}, {0, 255, 109, 97, 139},
        // ...and sticks held when the controller connected.
        {0, 255, 146, 115, 139}, {0, 255, 200, 115, 139}, {0, 255, 1, 115, 139}, {0, 255, 255, 115, 139},
        {-32768, 32767, 2000, -3276, 5276}, {-32768, 32767, -20000, -3276, 3276}};
    for (const auto & test : cases)
    {
        TestManager manager;
        manager.init();
        manager.addMapping(vendor, product, testElement, test.min, test.max, XAxis, FSInputChanged);
        const idNumber id = manager.connect(vendor, product, {{testElement, test.min, test.max}});
        FSUSBJoyStickInputElement & element = manager.element(id, testElement);
        element.recalibrate(test.first, test.min, test.max);
        FS_CHECK(element.getDeadZoneMin() == test.deadMin && element.getDeadZoneMax() == test.deadMax);
    }
}

FS_TEST(dead_zone_does_not_learn_a_moved_stick)
{
    TestManager manager;
    manager.init();
    manager.addMapping(vendor, product, testElement, 0, 255, XAxis, FSInputChanged);
    const idNumber id = manager.connect(vendor, product, {{testElement, 0, 255}});
    FSUSBJoyStickInputElement & element = manager.element(id, testElement);
    element.recalibrate(128, 0, 255);
    FS_CHECK(element.getDeadZoneMin() == 115 && element.getDeadZoneMax() == 140);
    // Jitter around the resting value right after connecting widens it...
    manager.send(id, testElement, 142);
    manager.send(id, testElement, 113);
    FS_CHECK(element.getDeadZoneMin() == 113 && element.getDeadZoneMax() == 142);
    // ...but a full or a slow sweep of the stick does not.
    manager.send(id, testElement, 0);
    manager.send(id, testElement, 255);
    for (int value = 128; value <= 255; ++value)
        manager.send(id, testElement, value);
    FS_CHECK(element.getDeadZoneMin() == 113 && element.getDeadZoneMax() == 152);
}

FS_TEST(mapping_built_in_events)
{
    TestManager manager;
    manager.init();
    EventRecorder events;
    manager.ListenForAllJoysticksForEventTypes(AllEventTypes, events);
    const idNumber id = manager.connect(LogitechVendorID, LogitechGamepadF310,
        {{0x00090001, 0, 1}, {0x0009000c, 0, 1}, {0x00010032, 0, 255}});
    manager.send(id, 0x00090001, 1);
    manager.send(id, 0x00090001, 0);
    manager.send(id, 0x0009000c, 1);
    manager.send(id, 0x00010032, 255);
    FS_CHECK(events.events.size() == 5);
    FS_CHECK(events.events[0].kind == 'c');
    FS_CHECK(events.events[1].kind == 'D' && events.events[1].input == ButtonA);
    FS_CHECK(events.events[2].kind == 'U' && events.events[2].input == ButtonA);
    FS_CHECK(events.events[3].kind == 'D' && events.events[3].input == DPadUp);
    FS_CHECK(events.events[4].kind == 'M' && events.events[4].input == Trigger1);
    FS_CHECK(events.events[4].value == 1.0f);

    // Replacing a built-in mapping.
    manager.removeMappings(LogitechVendorID, LogitechGamepadF310);
    manager.addMapping(LogitechVendorID, LogitechGamepadF310, 0x00090001, ButtonY);
    manager.send(id, 0x00090001, 1);
    FS_CHECK(events.events.back().input == ButtonY);
    FS_CHECK(manager.getMappingSource(LogitechVendorID, LogitechGamepadF310) == FSMappingApplication);
    manager.UnListenForAllJoysticksForEventTypes(AllEventTypes, events);
}

FS_TEST(mapping_source_times_apply_to_one_report)
{
    TestManager manager;
    manager.init();
    EventRecorder events;
    manager.ListenForAllJoysticksForEventTypes(AllEventTypes, events);
    const idNumber id = manager.connect(LogitechVendorID, LogitechGamepadF310, {{0x00090001, 0, 1}});
    FSTimestamp time;
    time.nanoseconds = 123456789;
    time.source = FSTimestampOSEvent;
    time.domain = FSClockAppleMachAbsolute;

    struct Times : IFSJoystickListener
    {
        std::vector<FSTimestamp> seen;
        void onButtonDown(FSDeviceInputEvent event) override { seen.push_back(event.getSourceTimestamp()); }
        void onButtonUp(FSDeviceInputEvent event) override { seen.push_back(event.getSourceTimestamp()); }
        void onStickMove(FSDeviceInputEvent) override {}
        void onConnect(FSBaseEvent) override {}
        void onDisconnect(FSBaseEvent) override {}
    } times;
    manager.ListenForAllJoysticksForEventTypes(FS_BUTTON_EVENT, times);
    manager.send(id, 0x00090001, 1);
    manager.setSourceTimestamp(time);
    manager.send(id, 0x00090001, 0);
    manager.setSourceTimestamp(FSTimestamp());
    manager.send(id, 0x00090001, 1);
    FS_CHECK(times.seen.size() == 3);
    FS_CHECK(!times.seen[0].isAvailable());
    FS_CHECK(times.seen[1].isAvailable() && times.seen[1].nanoseconds == 123456789);
    FS_CHECK(!times.seen[2].isAvailable());
    manager.UnListenForAllJoysticksForEventTypes(FS_BUTTON_EVENT, times);
    manager.UnListenForAllJoysticksForEventTypes(AllEventTypes, events);
}

FS_TEST(mapping_unknown_inputs_without_mapping)
{
    TestManager manager;
    manager.init();
    manager.setFallbackMappings(FSFallbackNone);
    EventRecorder events;
    manager.ListenForAllJoysticksForEventTypes(AllEventTypes, events);
    const idNumber id = manager.connect(UnknownVendor, UnknownProduct, {{ButtonElement1, 0, 1}, {HatElement, 0, 7}});
    manager.send(id, ButtonElement1, 1);
    manager.send(id, HatElement, 3);
    FS_CHECK(events.events.size() == 3);
    FS_CHECK(events.events[1].kind == '?' && events.events[1].input == Unknown_Button);
    FS_CHECK(events.events[2].input == Unknown_Dpad);
    manager.UnListenForAllJoysticksForEventTypes(AllEventTypes, events);
}
