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
#include "FSTestSupport.h"

using namespace fstest;

namespace
{
    const std::vector<ElementSpec> f310Elements = {{0x00090001, 0, 1}, {0x00010030, -32768, 32767}, {0x00010032, 0, 255}};

    // Removes listeners (itself included) while it is being called.
    class RemovingListener : public IFSRawInputListener
    {
    public:
        RemovingListener(IFSDeviceManager & manager) : _manager(manager) {}
        void onRawInput(const FSRawInputEvent &) override
        {
            ++calls;
            for (IFSRawInputListener * listener : toRemove)
                _manager.removeRawInputListener(*listener);
            if (toAdd != NULL)
                _manager.addRawInputListener(*toAdd);
        }
        int calls = 0;
        std::vector<IFSRawInputListener *> toRemove;
        IFSRawInputListener * toAdd = NULL;
    private:
        IFSDeviceManager & _manager;
    };
}

FS_TEST(raw_values_before_mapping)
{
    TestManager manager;
    manager.init();
    RawRecorder raw;
    EventRecorder events;
    manager.addRawInputListener(raw);
    manager.ListenForAllJoysticksForEventTypes(AllEventTypes, events);
    const idNumber id = manager.connect(LogitechVendorID, LogitechGamepadF310, f310Elements);

    manager.send(id, 0x00090001, 1);
    manager.send(id, 0x00010032, 200);
    FS_CHECK(raw.events.size() == 2);
    FS_CHECK(raw.events[0].deviceID == id && raw.events[0].elementID == 0x00090001 && raw.events[0].value == 1);
    FS_CHECK(raw.events[0].minimum == 0 && raw.events[0].maximum == 1);
    FS_CHECK(raw.events[0].valueSource == FSInfoHardware);
    FS_CHECK(raw.events[1].value == 200 && raw.events[1].maximum == 255);
    // The mapped, normalized input still arrives.
    FS_CHECK(events.count('D') == 1);
    FS_CHECK(events.events.back().kind == 'M' && events.events.back().input == Trigger1);
    manager.removeRawInputListener(raw);
    manager.UnListenForAllJoysticksForEventTypes(AllEventTypes, events);
}

FS_TEST(raw_values_for_unmapped_controllers)
{
    TestManager manager;
    manager.init();
    RawRecorder raw;
    manager.addRawInputListener(raw);
    const idNumber id = manager.connect(UnknownVendor, UnknownProduct, {{VendorElement, 0, 1000}});
    manager.send(id, VendorElement, 734);
    FS_CHECK(raw.events.size() == 1 && raw.events[0].value == 734 && raw.events[0].maximum == 1000);
    manager.removeRawInputListener(raw);
}

FS_TEST(raw_values_carry_the_source_time)
{
    TestManager manager;
    manager.init();
    RawRecorder raw;
    manager.addRawInputListener(raw);
    const idNumber id = manager.connect(UnknownVendor, UnknownProduct, {{ButtonElement1, 0, 1}});
    FSTimestamp time;
    time.nanoseconds = 987654321;
    time.resolutionNanoseconds = 1000;
    time.source = FSTimestampOSEvent;
    time.domain = FSClockAppleMachAbsolute;
    manager.send(id, ButtonElement1, 1);
    manager.setSourceTimestamp(time);
    manager.send(id, ButtonElement1, 0);
    manager.setSourceTimestamp(FSTimestamp());
    FS_CHECK(raw.events.size() == 2);
    FS_CHECK(!raw.events[0].sourceTimestamp.isAvailable());
    FS_CHECK(raw.events[1].sourceTimestamp.isAvailable() && raw.events[1].sourceTimestamp.nanoseconds == 987654321);
    manager.removeRawInputListener(raw);
}

FS_TEST(raw_listener_added_once)
{
    TestManager manager;
    manager.init();
    FS_CHECK(!manager.hasRawInputListeners());
    RawRecorder raw;
    manager.addRawInputListener(raw);
    manager.addRawInputListener(raw);
    FS_CHECK(manager.hasRawInputListeners());
    const idNumber id = manager.connect(UnknownVendor, UnknownProduct, {{ButtonElement1, 0, 1}});
    manager.send(id, ButtonElement1, 1);
    FS_CHECK(raw.events.size() == 1);
    manager.removeRawInputListener(raw);
    FS_CHECK(!manager.hasRawInputListeners());
    manager.send(id, ButtonElement1, 0);
    FS_CHECK(raw.events.size() == 1);
}

FS_TEST(raw_listener_removed_during_a_call)
{
    TestManager manager;
    manager.init();
    RemovingListener remover(manager);
    RawRecorder later;
    remover.toRemove.push_back(&remover);
    remover.toRemove.push_back(&later);
    manager.addRawInputListener(remover);
    manager.addRawInputListener(later);
    const idNumber id = manager.connect(UnknownVendor, UnknownProduct, {{ButtonElement1, 0, 1}});
    manager.send(id, ButtonElement1, 1);
    // Both were removed during the first call: neither is called again.
    FS_CHECK(remover.calls == 1 && later.events.empty());
    FS_CHECK(!manager.hasRawInputListeners());
    manager.send(id, ButtonElement1, 0);
    FS_CHECK(remover.calls == 1 && later.events.empty());
}

FS_TEST(raw_listener_added_during_a_call)
{
    TestManager manager;
    manager.init();
    RemovingListener adder(manager);
    RawRecorder added;
    adder.toAdd = &added;
    manager.addRawInputListener(adder);
    const idNumber id = manager.connect(UnknownVendor, UnknownProduct, {{ButtonElement1, 0, 1}});
    manager.send(id, ButtonElement1, 1);
    manager.send(id, ButtonElement1, 0);
    // Added during the first call, it receives at least every later value.
    FS_CHECK(adder.calls == 2 && !added.events.empty() && added.events.back().value == 0);
    manager.removeRawInputListener(adder);
    manager.removeRawInputListener(added);
}

FS_TEST(raw_listener_on_composite_manager)
{
    TestCompositeManager manager;
    manager.init();
    RawRecorder raw;
    manager.addRawInputListener(raw);
    const idNumber first = manager.backend(0).connect(UnknownVendor, UnknownProduct, {{ButtonElement1, 0, 1}});
    const idNumber second = manager.backend(1).connect(UnknownVendor, UnknownProduct, {{ButtonElement1, 0, 1}});
    manager.backend(0).send(first, ButtonElement1, 1);
    manager.backend(1).send(second, ButtonElement1, 1);
    FS_CHECK(raw.events.size() == 2 && first != second);
    manager.removeRawInputListener(raw);
    manager.backend(0).send(first, ButtonElement1, 0);
    FS_CHECK(raw.events.size() == 2);
}
