/**************************************************************************
Created by Alan Uthoff on 12/21/2026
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

// The values applications receive for a control's raw values: every range
// becomes -1 to 1, as applications already rely on.
#include "FSTestSupport.h"
#include <chrono>
#include <thread>

using namespace fstest;

namespace
{
    const vendorIDType vendor = 12345;
    const productIDType product = 54321;
    const idNumber testElement = 70000;

    // One controller with one mapped control, which reports raw values.
    struct Control
    {
        TestManager manager;
        EventRecorder events;
        idNumber id;

        Control(minMaxNumber min, minMaxNumber max, FSDeviceInput input)
        {
            manager.init();
            manager.ListenForAllJoysticksForEventTypes(AllEventTypes, events);
            if (min == 0 && max == 1)
                manager.addMapping(vendor, product, testElement, input);
            else
                manager.addMapping(vendor, product, testElement, min, max, input, FSInputChanged);
            id = manager.connect(vendor, product, {{testElement, min, max}});
        }
        ~Control() { manager.UnListenForAllJoysticksForEventTypes(AllEventTypes, events); }

        float send(physicalValueNumber value)
        {
            events.events.clear();
            manager.send(id, testElement, value);
            return events.events.size() == 1 ? events.events[0].value : 1000.0f;
        }
    };

    bool near(float value, float expected, float tolerance = 0.001f)
    {
        return value > expected - tolerance && value < expected + tolerance;
    }
}

FS_TEST(normalized_sticks)
{
    struct { minMaxNumber min, middle, max; FSDeviceInput input; } sticks[] = {
        {0, 128, 255, XAxis}, {-127, 0, 127, YAxis}, {-32768, 0, 32767, XAxis2}, {0, 32768, 65535, YAxis2}};
    TestManager manager;
    EventRecorder events;
    manager.init();
    std::vector<ElementSpec> elements;
    for (const auto & stick : sticks)
    {
        const idNumber element = testElement + elements.size();
        manager.addMapping(vendor, product, element, stick.min, stick.max, stick.input, FSInputChanged);
        elements.push_back({element, stick.min, stick.max});
    }
    const idNumber id = manager.connect(vendor, product, elements);
    manager.ListenForAllJoysticksForEventTypes(AllEventTypes, events);
    auto send = [&](size_t index, minMaxNumber value)
    {
        events.events.clear();
        manager.send(id, elements[index].id, value);
        return events.events.size() == 1 ? events.events[0].value : 1000.0f;
    };
    for (size_t index = 0; index < elements.size(); ++index)
    {
        manager.element(id, elements[index].id).recalibrate(sticks[index].middle, sticks[index].min, sticks[index].max);
        send(index, sticks[index].middle);
        // A stick reads 0 until its resting range is learned.
        FS_CHECK(send(index, sticks[index].max) == 0.0f);
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1100));
    for (size_t index = 0; index < elements.size(); ++index)
    {
        send(index, sticks[index].middle); // The value that ends the learning.
        FS_CHECK(send(index, sticks[index].min) == -1.0f);
        FS_CHECK(send(index, sticks[index].middle) == 0.0f); // Exactly, by the dead zone.
        FS_CHECK(send(index, sticks[index].max) == 1.0f);
        const minMaxNumber half = sticks[index].middle + (sticks[index].max - sticks[index].middle) / 2;
        FS_CHECK(near(send(index, half), 0.5f, 0.01f)); // No rescaling after the dead zone.
    }
    manager.UnListenForAllJoysticksForEventTypes(AllEventTypes, events);
}

FS_TEST(normalized_triggers)
{
    // A trigger's range is -1 to 1 too: -1 at rest, 0 halfway.
    struct { minMaxNumber min, max; } ranges[] = {{0, 255}, {0, 1023}, {0, 65535}};
    for (const auto & range : ranges)
    {
        Control trigger(range.min, range.max, Trigger1);
        FS_CHECK(trigger.send(range.max) == 1.0f);
        FS_CHECK(near(trigger.send((range.max + 1) / 2), 1.0f / range.max));
        FS_CHECK(trigger.send(range.min) == -1.0f);
        FS_CHECK(trigger.events.events[0].kind == 'M');
    }
}

FS_TEST(normalized_buttons)
{
    Control button(0, 1, ButtonA);
    FS_CHECK(button.send(1) == 1.0f && button.events.events[0].kind == 'D');
    FS_CHECK(button.send(0) == -1.0f && button.events.events[0].kind == 'U');
}

FS_TEST(normalized_hat_directions)
{
    // A D-pad direction from a hat switch carries the hat's own value, mapped
    // like any other: use the event, or whether it is pressed, not the value.
    const FSDeviceInput directions[] = {DPadUp, DPadRight, DPadDown, DPadLeft};
    TestManager manager;
    EventRecorder events;
    manager.init();
    for (int index = 0; index < 4; ++index)
        manager.addMapping(vendor, product, HatElement, index * 2, index * 2, directions[index], FSInputPressed);
    const idNumber id = manager.connect(vendor, product, {{HatElement, 0, 7}});
    manager.ListenForAllJoysticksForEventTypes(AllEventTypes, events);
    for (int index = 0; index < 4; ++index)
    {
        events.events.clear();
        manager.send(id, HatElement, index * 2);
        FS_CHECK(events.events.size() == 1 && events.events[0].kind == 'D' && events.events[0].input == directions[index]);
        FS_CHECK(near(events.events.at(0).value, index * 2 * 2 / 7.0f - 1.0f));
    }
    manager.UnListenForAllJoysticksForEventTypes(AllEventTypes, events);
}

FS_TEST(normalized_values_leave_raw_values_alone)
{
    Control stick(0, 255, XAxis);
    RawRecorder raw;
    stick.manager.addRawInputListener(raw);
    stick.send(0);
    stick.send(130); // In the dead zone: 0 for applications, unchanged as raw input.
    stick.send(255);
    FS_CHECK(raw.events.size() == 3);
    const int expected[] = {0, 130, 255};
    for (size_t index = 0; index < raw.events.size(); ++index)
        FS_CHECK(raw.events[index].value == expected[index] && raw.events[index].minimum == 0 && raw.events[index].maximum == 255);
    stick.manager.removeRawInputListener(raw);
}
