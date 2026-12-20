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
#pragma once
// Controller-free test support: a manager and controllers driven by the
// tests in place of a platform backend, event recorders and a minimal test
// runner (no third-party framework).
#include "USB/common/FSUpdatableJoystickDeviceManager.h"
#include "USB/common/FSUSBJoystick.h"
#include "USB/common/FSMultJoystickDeviceManger.h"
#include "Interfaces/IFSJoystickListener.h"
#include "Interfaces/IFSRawInputListener.h"
#include "Interfaces/IFSMappingProvider.h"
#include "Interfaces/IFSExtension.h"
#include <algorithm>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fstest
{
    using namespace freestick;

    void fail(const char * file, int line, const char * expression);

#define FS_CHECK(expression) \
    do { if (!(expression)) ::fstest::fail(__FILE__, __LINE__, #expression); } while (0)

    typedef void (*TestFunction)();
    struct TestRegistrar
    {
        TestRegistrar(const char * name, TestFunction function);
    };

#define FS_TEST(name) \
    static void name(); \
    static ::fstest::TestRegistrar name##_registrar(#name, name); \
    static void name()

    // HID usages as FreeStick element IDs: (usage page << 16) | usage.
    const idNumber ButtonElement1 = 0x00090001;   // Button page, button 1
    const idNumber ButtonElement2 = 0x00090002;
    const idNumber XAxisElement = 0x00010030;     // Generic Desktop X
    const idNumber RzAxisElement = 0x00010035;    // Generic Desktop Rz
    const idNumber HatElement = 0x00010039;       // Generic Desktop hat switch
    const idNumber VendorElement = 0xff000001;    // vendor-defined page

    // A vendor and product ID that FreeStick has no mapping for.
    const vendorIDType UnknownVendor = 0xf5f5;
    const productIDType UnknownProduct = 0x0101;

    struct ElementSpec
    {
        idNumber id;
        minMaxNumber min;
        minMaxNumber max;
    };

    // A controller described the way a HID backend describes one: IDs and
    // element usages from the device. platformMapped makes it behave like a
    // controller the platform has mapped (GameController, XInput, Android).
    class TestJoystick : public FSUSBJoystick
    {
    public:
        TestJoystick(idNumber id, vendorIDType vendorID, productIDType productID, bool platformMapped,
                     bool identified)
            : FSUSBJoystick(id, 0, 0, 0, false, vendorID, productID), _platformMapped(platformMapped),
              _identified(identified) {}
        void describe(FSDeviceCapabilities & capabilities) const override
        {
            FSUSBJoystick::describe(capabilities);
            capabilities.vendorIDSource = _identified ? FSInfoHardware : FSInfoUnknown;
            capabilities.productIDSource = _identified ? FSInfoHardware : FSInfoUnknown;
            capabilities.elementsSource = FSInfoHardware;
        }
        void describeElement(const FSUSBJoyStickInputElement & element,
                             FSElementCapabilities & capabilities) const override
        {
            describeElementValues(element, capabilities, FSInfoHardware);
            describeHIDUsage(capabilities, FSInfoHardware, FSInfoHardware);
        }
        bool hasPlatformMapping() const override { return _platformMapped; }
        FSInfoSource getRawValueSource() const override { return FSInfoHardware; }
    private:
        bool _platformMapped;
        bool _identified;
    };

    enum JoystickKind
    {
        HIDJoystick,          // identified, mapped by FreeStick's tables
        UnidentifiedJoystick, // no vendor or product ID from the platform
        PlatformMapped,       // mapped by the platform
        PlainJoystick         // FSUSBJoystick with no description at all
    };

    // A manager whose controllers the tests connect and drive, dispatching
    // every value as the WebHID backend does.
    class TestManager : public FSUpdatableJoystickDeviceManager
    {
    public:
        using FSBaseManager::setSourceTimestamp;
        using FSUSBDeviceManager::doesDeviceHaveDeviceInput;

        idNumber connect(vendorIDType vendorID, productIDType productID, const std::vector<ElementSpec> & elements,
                         JoystickKind kind = HIDJoystick)
        {
            const idNumber id = getNextID();
            FSUSBJoystick * joystick = kind == PlainJoystick
                ? new FSUSBJoystick(id, 0, 0, 0, false, vendorID, productID)
                : new TestJoystick(id, vendorID, productID, kind == PlatformMapped, kind != UnidentifiedJoystick);
            int index = 0;
            for (const ElementSpec & spec : elements)
            {
                FSUSBJoyStickInputElement element(spec.id, id, spec.min, spec.max, vendorID, productID, this, 0, ++index);
                joystick->addInputElement(element);
            }
            addDevice(joystick);
            return id;
        }
        void disconnect(idNumber deviceID)
        {
            removeDevice(const_cast<FSBaseDevice *>(getDevice(deviceID)));
        }
        FSUSBJoyStickInputElement & element(idNumber deviceID, idNumber elementID)
        {
            const FSUSBJoystick * joystick = static_cast<const FSUSBJoystick *>(getDevice(deviceID));
            if (joystick == NULL || joystick->findInputElement(elementID) == NULL)
                throw std::runtime_error("no such element");
            return *const_cast<FSUSBJoyStickInputElement *>(joystick->findInputElement(elementID));
        }
        // One value from the controller, as a backend reports it.
        void send(idNumber deviceID, idNumber elementID, physicalValueNumber value)
        {
            updateEvents(deviceID, &element(deviceID, elementID), value);
        }
        void updateEvents(idNumber deviceID, FSUSBJoyStickInputElement * element, physicalValueNumber value) override
        {
            FSUSBJoystickDeviceManager::updateEvents(deviceID, element, value);
        }
    };

    // Two test backends behind one manager, as on macOS, Windows and the web.
    class TestCompositeManager : public FSMultJoystickDeviceManger
    {
    public:
        TestCompositeManager()
        {
            managers.push_back(unique_ptr_of_managers(new TestManager()));
            managers.push_back(unique_ptr_of_managers(new TestManager()));
        }
        TestManager & backend(size_t index) { return *static_cast<TestManager *>(managers.at(index).get()); }
    };

    struct InputRecord
    {
        char kind;            // 'c' connect, 'd' disconnect, 'D' button down, 'U' button up, 'M' move, '?' unknown
        idNumber deviceID;
        FSDeviceInput input;
        float value;
    };

    class EventRecorder : public IFSJoystickListener
    {
    public:
        std::vector<InputRecord> events;
        void onButtonDown(FSDeviceInputEvent event) override { add('D', event); }
        void onButtonUp(FSDeviceInputEvent event) override { add('U', event); }
        void onStickMove(FSDeviceInputEvent event) override { add('M', event); }
        void onUnknownChanged(FSDeviceInputEvent event) override { add('?', event); }
        void onConnect(FSBaseEvent event) override { addDevice('c', event); }
        void onDisconnect(FSBaseEvent event) override { addDevice('d', event); }
        size_t count(char kind) const
        {
            size_t total = 0;
            for (const InputRecord & record : events)
                total += record.kind == kind ? 1 : 0;
            return total;
        }
    private:
        void add(char kind, const FSDeviceInputEvent & event)
        {
            InputRecord record = {kind, event.getDeviceID(), event.getInputType(), event.getNewInputValue()};
            events.push_back(record);
        }
        void addDevice(char kind, const FSBaseEvent & event)
        {
            InputRecord record = {kind, event.getDeviceID(), LastInput, 0};
            events.push_back(record);
        }
    };

    const unsigned int AllEventTypes = FS_JOYSTICK_CONNECTED_EVENT | FS_JOYSTICK_DISCONNECT_EVENT | FS_BUTTON_EVENT |
                                       FS_AXIS_EVENT | FS_TRIGGER_EVENT | FS_UNKNOWN_EVENT;

    class RawRecorder : public IFSRawInputListener
    {
    public:
        std::vector<FSRawInputEvent> events;
        void onRawInput(const FSRawInputEvent & event) override { events.push_back(event); }
    };

    // Answers with a fixed result and counts the requests.
    class TestProvider : public IFSMappingProvider
    {
    public:
        explicit TestProvider(const char * name, bool answer = true) : _name(name), answer(answer) {}
        const char * getName() const override { return _name; }
        bool provideMapping(const FSMappingRequest & request, std::vector<FSMappingEntry> & entries) override
        {
            ++requests;
            lastRequest = request;
            entries = mapping;
            return answer;
        }
        void mapButton(idNumber elementID, FSDeviceInput input)
        {
            FSMappingEntry entry;
            entry.elementID = elementID;
            entry.input = input;
            mapping.push_back(entry);
        }
        void mapRange(idNumber elementID, minMaxNumber min, minMaxNumber max, FSDeviceInput input)
        {
            FSMappingEntry entry;
            entry.elementID = elementID;
            entry.isRange = true;
            entry.minimum = min;
            entry.maximum = max;
            entry.input = input;
            entry.action = FSInputChanged;
            mapping.push_back(entry);
        }
        const char * _name;
        bool answer;
        int requests = 0;
        FSMappingRequest lastRequest;
        std::vector<FSMappingEntry> mapping;
    };

    inline bool contains(const std::vector<FSDeviceInput> & inputs, FSDeviceInput input)
    {
        return std::find(inputs.begin(), inputs.end(), input) != inputs.end();
    }

    inline const FSElementCapabilities * findElement(const std::vector<FSElementCapabilities> & elements, idNumber id)
    {
        for (const FSElementCapabilities & element : elements)
            if (element.elementID == id)
                return &element;
        return NULL;
    }
}
