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
    std::vector<std::string> lifecycleLog;

    // Registers a joystick listener and a raw input listener while attached.
    class ListeningExtension : public IFSExtension
    {
    public:
        explicit ListeningExtension(const char * name, bool accept = true, uint32_t version = FREESTICK_EXTENSION_INTERFACE_VERSION)
            : _name(name), _accept(accept), _version(version) {}
        uint32_t getInterfaceVersion() const override { return _version; }
        const char * getName() const override { return _name; }
        bool attach(IFSDeviceManager & manager) override
        {
            ++attaches;
            lifecycleLog.push_back(std::string("attach ") + _name);
            if (!_accept)
                return false;
            attachedTo = &manager;
            manager.ListenForAllJoysticksForEventTypes(AllEventTypes, events);
            manager.addRawInputListener(raw);
            std::vector<idNumber> ids;
            manager.getDeviceIDs(ids);
            devicesAtAttach = ids.size();
            return true;
        }
        void detach(IFSDeviceManager & manager) override
        {
            ++detaches;
            lifecycleLog.push_back(std::string("detach ") + _name);
            manager.UnListenForAllJoysticksForEventTypes(AllEventTypes, events);
            manager.removeRawInputListener(raw);
            attachedTo = NULL;
        }
        int attaches = 0;
        int detaches = 0;
        size_t devicesAtAttach = 0;
        IFSDeviceManager * attachedTo = NULL;
        EventRecorder events;
        RawRecorder raw;
    private:
        const char * _name;
        bool _accept;
        uint32_t _version;
    };

    const std::vector<ElementSpec> oneButton = {{ButtonElement1, 0, 1}};
}

FS_TEST(extension_add_and_remove)
{
    TestManager manager;
    manager.init();
    ListeningExtension extension("a");
    FS_CHECK(manager.addExtension(extension));
    FS_CHECK(extension.attaches == 1 && extension.attachedTo == &manager);
    // Adding it again changes nothing.
    FS_CHECK(manager.addExtension(extension));
    FS_CHECK(extension.attaches == 1);
    manager.removeExtension(extension);
    FS_CHECK(extension.detaches == 1 && extension.attachedTo == NULL);
    // Removing one that is not added does nothing.
    manager.removeExtension(extension);
    FS_CHECK(extension.detaches == 1);
    // It can be added again.
    FS_CHECK(manager.addExtension(extension));
    FS_CHECK(extension.attaches == 2);
    manager.removeExtension(extension);
}

FS_TEST(extension_other_major_version_refused)
{
    TestManager manager;
    manager.init();
    ListeningExtension newer("newer", true, 0x00020000u);
    FS_CHECK(!manager.addExtension(newer));
    FS_CHECK(newer.attaches == 0);
    // A newer minor version of the same major version is accepted.
    ListeningExtension minor("minor", true, FREESTICK_EXTENSION_INTERFACE_VERSION + 1);
    FS_CHECK(manager.addExtension(minor));
    manager.removeExtension(minor);
    FS_CHECK(minor.detaches == 1);
}

FS_TEST(extension_declining_is_not_added)
{
    TestManager manager;
    manager.init();
    ListeningExtension declining("declining", false);
    FS_CHECK(!manager.addExtension(declining));
    FS_CHECK(declining.attaches == 1);
    manager.removeExtension(declining);
    FS_CHECK(declining.detaches == 0);
}

FS_TEST(extension_detached_when_manager_destroyed)
{
    ListeningExtension first("first");
    ListeningExtension second("second");
    lifecycleLog.clear();
    {
        TestManager manager;
        manager.init();
        FS_CHECK(manager.addExtension(first));
        FS_CHECK(manager.addExtension(second));
        manager.connect(UnknownVendor, UnknownProduct, oneButton);
    }
    // Most recently added first.
    FS_CHECK(lifecycleLog.size() == 4);
    FS_CHECK(lifecycleLog[2] == "detach second" && lifecycleLog[3] == "detach first");
    FS_CHECK(first.attachedTo == NULL && second.attachedTo == NULL);
}

FS_TEST(extension_sees_connect_input_and_disconnect)
{
    TestManager manager;
    manager.init();
    const idNumber before = manager.connect(UnknownVendor, UnknownProduct, oneButton);
    ListeningExtension extension("listening");
    FS_CHECK(manager.addExtension(extension));
    // Controllers connected before the extension are listed to it.
    FS_CHECK(extension.devicesAtAttach == 1);

    const idNumber id = manager.connect(LogitechVendorID, LogitechGamepadF310, {{0x00090001, 0, 1}});
    manager.send(id, 0x00090001, 1);
    manager.send(id, 0x00090001, 0);
    manager.disconnect(id);
    manager.disconnect(before);

    const std::vector<InputRecord> & events = extension.events.events;
    FS_CHECK(events.size() == 6);
    // A new listener receives a connect event for each connected controller.
    FS_CHECK(events[0].kind == 'c' && events[0].deviceID == before);
    FS_CHECK(events[1].kind == 'c' && events[1].deviceID == id);
    FS_CHECK(events[2].kind == 'D' && events[2].input == ButtonA);
    FS_CHECK(events[3].kind == 'U' && events[3].input == ButtonA);
    FS_CHECK(events[4].kind == 'd' && events[4].deviceID == id);
    FS_CHECK(events[5].kind == 'd' && events[5].deviceID == before);
    FS_CHECK(extension.raw.events.size() == 2);
    manager.removeExtension(extension);
}

FS_TEST(extension_on_composite_manager)
{
    TestCompositeManager manager;
    manager.init();
    ListeningExtension extension("composite");
    FS_CHECK(manager.addExtension(extension));
    FS_CHECK(extension.attachedTo == &manager);

    // Each backend's controllers reach the extension's listeners.
    const idNumber first = manager.backend(0).connect(UnknownVendor, UnknownProduct, oneButton);
    const idNumber second = manager.backend(1).connect(LogitechVendorID, LogitechGamepadF310, {{0x00090001, 0, 1}});
    manager.backend(0).send(first, ButtonElement1, 1);
    manager.backend(1).send(second, 0x00090001, 1);
    FS_CHECK(extension.events.count('c') == 2);
    FS_CHECK(extension.raw.events.size() == 2);
    FS_CHECK(extension.raw.events[0].deviceID == first && extension.raw.events[1].deviceID == second);

    std::vector<idNumber> ids;
    manager.getDeviceIDs(ids);
    FS_CHECK(ids.size() == 2 && ids[0] < ids[1]);
    FSDeviceCapabilities capabilities;
    FS_CHECK(manager.getDeviceCapabilities(second, capabilities));
    FS_CHECK(capabilities.vendorID == LogitechVendorID && capabilities.mappingSource == FSMappingBuiltIn);
    FS_CHECK(manager.getMappingSource(LogitechVendorID, LogitechGamepadF310) == FSMappingBuiltIn);

    manager.removeExtension(extension);
    manager.backend(0).send(first, ButtonElement1, 0);
    FS_CHECK(extension.raw.events.size() == 2);
}
