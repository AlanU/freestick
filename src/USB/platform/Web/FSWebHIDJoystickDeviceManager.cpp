/**************************************************************************
   Created by Alan Uthoff on 12/13/2026
   Copyright (C) 2026.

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
#include "USB/platform/Web/FSWebHIDJoystickDeviceManager.h"
#include "USB/common/FSUSBJoyStickInputElement.h"
#include "../src/3rdParty/EELog/src/EELog.h"
#include <cmath>
#include <ctime>
#include <limits>
#include <emscripten.h>

using namespace freestick;

namespace
{
    FSWebHIDJoystickDeviceManager * activeManager = nullptr;

    // Reads bitSize (1-32) bits starting at bitOffset, least significant bit
    // first, as HID reports are laid out. Returns false past the end.
    bool readField(const uint8_t * data, int length, uint32_t bitOffset, uint32_t bitSize, uint32_t & out)
    {
        const uint32_t first = bitOffset >> 3;
        const uint32_t last = (bitOffset + bitSize - 1) >> 3;
        if (length <= 0 || last >= static_cast<uint32_t>(length))
            return false;
        uint64_t raw = 0;
        for (uint32_t index = first; index <= last; ++index)
            raw |= static_cast<uint64_t>(data[index]) << (8 * (index - first));
        raw >>= (bitOffset & 7);
        const uint64_t mask = bitSize >= 32 ? 0xffffffffull : ((1ull << bitSize) - 1);
        out = static_cast<uint32_t>(raw & mask);
        return true;
    }
}

FSWebHIDJoystickDeviceManager::FSWebHIDJoystickDeviceManager()
{
}

FSWebHIDJoystickDeviceManager::~FSWebHIDJoystickDeviceManager()
{
    if (activeManager == this)
        activeManager = nullptr;
}

void FSWebHIDJoystickDeviceManager::init()
{
    FSUSBJoystickDeviceManager::init();
    activeManager = this;
    // Devices the glue opened before this manager existed are announced again.
    EM_ASM({
        if (Module['freestickWebHID']) Module['freestickWebHID']['announceAll']();
    });
}

void FSWebHIDJoystickDeviceManager::update()
{
    // Input arrives through browser events (inputReport), not by polling.
}

void FSWebHIDJoystickDeviceManager::updateEvents(idNumber joystickDeviceID, FSUSBJoyStickInputElement * elementDevice,
                                                 physicalValueNumber elementValue)
{
    FSUSBJoystickDeviceManager::updateEvents(joystickDeviceID, elementDevice, elementValue);
}

FSUSBElementInfoMap FSWebHIDJoystickDeviceManager::lookUpDeviceInputFromUSBID(
    vendorIDType vendorUSBID, productIDType productUSBID, idNumber controlID, minMaxNumber min,
    minMaxNumber max, physicalValueNumber value, bool forceAnalogLookup)
{
    // Windows' XInput HID layout: its own mapping (addXInputLayoutMapping)
    // or a runtime one has replaced the built-in mapping of these IDs.
    return FSUSBDeviceManager::lookUpDeviceInputFromUSBID(vendorUSBID, productUSBID, controlID, min, max,
                                                          value, forceAnalogLookup);
}

bool FSWebHIDJoystickDeviceManager::hasMapping(vendorIDType vendorID, productIDType productID) const
{
    // Lookups with operator[] leave empty entries behind, so a mapping
    // counts only when it has at least one control.
    const deviceID vendorProductID = createVPId(vendorID, productID);
    if (!usesMapping(vendorProductID))
        return false;
    const auto digital = _usageMapToInputEvent.find(vendorProductID);
    if (digital != _usageMapToInputEvent.end() && !digital->second.empty())
        return true;
    const auto range = _usageMapToInputRangeEvent.find(vendorProductID);
    if (range != _usageMapToInputRangeEvent.end())
    {
        for (const auto & control : range->second)
        {
            if (!control.second.empty())
                return true;
        }
    }
    return false;
}

bool FSWebHIDJoystickDeviceManager::usesMapping(deviceID vendorProductID) const
{
    // Windows' XInput HID layout mapping does not replace the browser's
    // gamepad (the full controller: separate triggers, Guide); the HID view
    // is hidden once they are paired. A runtime mapping does.
    return _xinputLayoutIDs.count(vendorProductID) == 0 || _runtimeMappingIDs.count(vendorProductID) != 0;
}

void FSWebHIDJoystickDeviceManager::updateDevicesForMappingChange(vendorIDType vendorUSBID,
                                                                  productIDType productUSBID)
{
    _runtimeMappingIDs.insert(createVPId(vendorUSBID, productUSBID));
    FSUSBDeviceManager::updateDevicesForMappingChange(vendorUSBID, productUSBID);
}

int FSWebHIDJoystickDeviceManager::buttonsChangedNear(double time, double window) const
{
    int changed = 0;
    for (const auto & entry : _devices)
    {
        const Device & device = entry.second;
        if (std::fabs(device.buttonChange - time) <= window ||
            std::fabs(device.previousButtonChange - time) <= window)
        {
            if (changed != 0)
                return -1;
            changed = entry.first;
        }
    }
    return changed;
}

bool FSWebHIDJoystickDeviceManager::isOpen(int handle) const
{
    return _devices.find(handle) != _devices.end();
}

bool FSWebHIDJoystickDeviceManager::isMapped(int handle) const
{
    const auto found = _devices.find(handle);
    return found != _devices.end() && hasMapping(found->second.vendorID, found->second.productID);
}

int FSWebHIDJoystickDeviceManager::nextHandle(int after) const
{
    const auto next = _devices.upper_bound(after);
    return next == _devices.end() ? 0 : next->first;
}

bool FSWebHIDJoystickDeviceManager::hasIDs(int handle, vendorIDType vendorID, productIDType productID) const
{
    const auto found = _devices.find(handle);
    return found != _devices.end() && found->second.vendorID == vendorID &&
           found->second.productID == productID;
}

bool FSWebHIDJoystickDeviceManager::getIDs(int handle, vendorIDType & vendorID, productIDType & productID) const
{
    const auto found = _devices.find(handle);
    if (found == _devices.end())
        return false;
    vendorID = found->second.vendorID;
    productID = found->second.productID;
    return true;
}

bool FSWebHIDJoystickDeviceManager::hasName(int handle, const std::string & name) const
{
    const auto found = _devices.find(handle);
    return found != _devices.end() && !name.empty() && found->second.name == name;
}

void FSWebHIDJoystickDeviceManager::setRumbleGamepad(int handle, int gamepadHandle)
{
    const auto found = _devices.find(handle);
    if (found == _devices.end())
        return;
    found->second.rumbleGamepad = gamepadHandle; // kept for listing it again
    if (found->second.hidden)
        return;
    FSWebHIDJoystick * joystick = dynamic_cast<FSWebHIDJoystick *>(
        const_cast<FSUSBJoystick *>(getUSBJoystickDevice(found->second.deviceID)));
    if (!joystick)
        return;
    const bool before = joystick->getForceFeedbackSupport();
    joystick->setRumbleGamepad(gamepadHandle);
    if (joystick->getForceFeedbackSupport() != before)
        describeAgain(found->second.deviceID);
}

idNumber FSWebHIDJoystickDeviceManager::listedDeviceID(int handle) const
{
    const auto found = _devices.find(handle);
    return found == _devices.end() || found->second.hidden ? 0 : found->second.deviceID;
}

bool FSWebHIDJoystickDeviceManager::findElement(int handle, FSDeviceInput input, FSWebHIDElementInfo & info) const
{
    const auto found = _devices.find(handle);
    if (found == _devices.end())
        return false;
    const Device & device = found->second;
    const deviceID vendorProductID = createVPId(device.vendorID, device.productID);
    const auto digital = _usageMapToInputEvent.find(vendorProductID);
    const auto ranges = _usageMapToInputRangeEvent.find(vendorProductID);
    for (const Field & field : device.fields)
    {
        bool gives = false;
        if (digital != _usageMapToInputEvent.end())
        {
            const auto button = digital->second.find(field.elementID);
            gives = button != digital->second.end() && button->second == input;
        }
        if (!gives && ranges != _usageMapToInputRangeEvent.end())
        {
            const auto element = ranges->second.find(field.elementID);
            if (element != ranges->second.end())
            {
                for (const FSUSBElementInfoMap & range : element->second)
                {
                    const FSDeviceInput mapped = range.getDeviceInput();
                    gives = gives || mapped == input || (FS_isCombinedTriggers(mapped) && FS_isTrigger(input));
                }
            }
        }
        if (!gives)
            continue;
        info.elementID = field.elementID;
        info.logicalMin = field.logicalMin;
        info.logicalMax = field.logicalMax;
        info.hasValue = field.hasLast;
        info.value = field.last;
        return true;
    }
    return false;
}

bool FSWebHIDJoystickDeviceManager::hasXInputLayout(int handle) const
{
    const auto found = _devices.find(handle);
    return found != _devices.end() && found->second.xinputLayout;
}

void FSWebHIDJoystickDeviceManager::setHidden(int handle, bool hidden)
{
    const auto found = _devices.find(handle);
    if (found == _devices.end() || found->second.hidden == hidden)
        return;
    Device & device = found->second;
    device.hidden = hidden;
    if (hidden)
    {
        EE_DEBUG << "WebHID controller hidden: vendor " << device.vendorID << " product "
                 << device.productID << std::endl;
        const idNumber deviceID = device.deviceID;
        device.deviceID = 0;
        removeDevice(const_cast<FSBaseDevice *>(getDevice(deviceID)));
    }
    else
    {
        EE_DEBUG << "WebHID controller listed again: vendor " << device.vendorID << " product "
                 << device.productID << std::endl;
        list(handle, device);
    }
}

void FSWebHIDJoystickDeviceManager::list(int handle, Device & device)
{
    device.deviceID = getNextID();
    FSWebHIDJoystick * joystick = new FSWebHIDJoystick(device.deviceID, handle, device.vendorID,
                                                       device.productID, device.productName,
                                                       device.forceFeedback);
    if (device.rumbleGamepad != 0)
        joystick->setRumbleGamepad(device.rumbleGamepad);
    joystick->setXInputLayout(device.xinputLayout);
    for (size_t index = 0; index < device.fields.size(); ++index)
    {
        Field & field = device.fields[index];
        // The resting value is not known until the next report, which
        // calibrates the element (see inputReport).
        field.seen = false;
        const minMaxNumber initial = field.logicalMin < 0 ? 0 : field.logicalMin;
        FSUSBJoyStickInputElement element(field.elementID, device.deviceID, field.logicalMin,
                                          field.logicalMax, device.vendorID, device.productID, *this,
                                          initial, static_cast<minMaxNumber>(index));
        joystick->addInputElement(element);
    }
    addDevice(joystick);
}

void FSWebHIDJoystickDeviceManager::describeAgain(idNumber deviceID)
{
    // Listeners read a controller's description when it connects: a
    // disconnect and a connect with the same ID, while the controller stays,
    // make them read it again.
    FSBaseEvent gone(FS_JOYSTICK_DISCONNECT_EVENT, FSInputChanged, static_cast<unsigned int>(std::time(0)), deviceID);
    updateEvent(gone);
    FSBaseEvent back(FS_JOYSTICK_CONNECTED_EVENT, FSInputChanged, static_cast<unsigned int>(std::time(0)), deviceID);
    updateEvent(back);
}

unsigned int FSWebHIDJoystickDeviceManager::countDevices(vendorIDType vendorID, productIDType productID,
                                                         bool mappedOnly) const
{
    if (mappedOnly && !hasMapping(vendorID, productID))
        return 0;
    unsigned int count = 0;
    for (const auto & entry : _devices)
    {
        if (entry.second.vendorID == vendorID && entry.second.productID == productID)
            ++count;
    }
    return count;
}

FSWebHIDJoystickDeviceManager * FSWebHIDJoystickDeviceManager::active()
{
    return activeManager;
}

uint8_t * FSWebHIDJoystickDeviceManager::buffer(int size)
{
    if (size <= 0)
        return nullptr;
    if (_buffer.size() < static_cast<size_t>(size))
        _buffer.resize(static_cast<size_t>(size));
    return _buffer.data();
}

void FSWebHIDJoystickDeviceManager::deviceAdded(int handle, vendorIDType vendorID, productIDType productID,
                                                const char * productName, const int32_t * items, int itemWords,
                                                bool forceFeedback, bool xinputLayout)
{
    if (_devices.find(handle) != _devices.end() || !items)
        return;
    if (xinputLayout)
    {
        EE_DEBUG << "WebHID controller with Windows' XInput HID layout: vendor " << vendorID << " product "
                 << productID << std::endl;
        _xinputLayoutIDs.insert(createVPId(vendorID, productID));
    }

    Device device;
    device.deviceID = 0;
    device.vendorID = vendorID;
    device.productID = productID;
    device.productName = productName ? productName : "";
    device.name = device.productName;
    device.name.erase(0, device.name.find_first_not_of(' '));
    device.name.erase(device.name.find_last_not_of(' ') + 1);
    device.forceFeedback = forceFeedback;
    device.xinputLayout = xinputLayout;
    std::map<int, uint32_t> reportBits;
    int word = 0;
    while (word + 9 <= itemWords)
    {
        const int reportID = items[word];
        const int flags = items[word + 1];
        const uint32_t reportSize = static_cast<uint32_t>(items[word + 2]);
        const uint32_t reportCount = static_cast<uint32_t>(items[word + 3]);
        const minMaxNumber logicalMin = items[word + 4];
        const minMaxNumber logicalMax = items[word + 5];
        const uint32_t usageMin = static_cast<uint32_t>(items[word + 6]);
        const uint32_t usageMax = static_cast<uint32_t>(items[word + 7]);
        const int usageCount = items[word + 8];
        const int32_t * usages = items + word + 9;
        word += 9 + (usageCount > 0 ? usageCount : 0);
        if (word > itemWords)
            break;

        uint32_t & bit = reportBits[reportID];
        for (uint32_t index = 0; index < reportCount; ++index)
        {
            const uint32_t offset = bit;
            bit += reportSize;
            // Padding and array (selector) fields only move the offset.
            if ((flags & (ItemConstant | ItemArray)) || reportSize == 0 || reportSize > 32)
                continue;
            uint32_t usage = 0;
            if (flags & ItemRange)
            {
                usage = usageMin + index;
                if (usage > usageMax)
                    usage = usageMax;
            }
            else if (usageCount > 0)
            {
                usage = static_cast<uint32_t>(usages[index < static_cast<uint32_t>(usageCount) ? index : usageCount - 1]);
            }
            else
            {
                continue;
            }
            const idNumber elementID = createIdForElement(usage & 0xffff, usage >> 16);
            bool known = false;
            for (const Field & other : device.fields)
                known = known || other.elementID == elementID;
            if (known)
                continue; // The first field with a usage is the element.

            Field field;
            field.reportID = reportID;
            field.bitOffset = offset;
            field.bitSize = reportSize;
            field.isSigned = logicalMin < 0;
            field.seen = false;
            field.elementID = elementID;
            field.logicalMin = logicalMin;
            field.logicalMax = logicalMax;
            field.hasLast = false;
            field.last = 0;
            device.fields.push_back(field);
        }
    }

    EE_DEBUG << "WebHID controller added: vendor " << vendorID << " product " << productID
             << " with " << device.fields.size() << " input fields" << std::endl;
    // Before the elements are created (list): they look up their mapping.
    // A runtime mapping of these IDs is kept.
    if (xinputLayout && _runtimeMappingIDs.count(createVPId(vendorID, productID)) == 0)
        addXInputLayoutMapping(device);
    Device & added = _devices[handle];
    added = device;
    ++_opened;
    list(handle, added);
}

void FSWebHIDJoystickDeviceManager::addXInputLayoutMapping(const Device & device)
{
    // Windows' HID view of an XInput controller, the same for every such
    // controller: buttons 1-10 are A, B, X, Y, LB, RB, Back, Start, L3, R3;
    // X/Y and Rx/Ry the sticks; the hat (first value up, clockwise; outside
    // its range at rest) the D-pad; and Z both triggers, at rest in the
    // middle, the left trigger toward the maximum (CombinedTriggersReversed).
    // Written to the tables directly: addMapping would count it as a
    // runtime mapping (updateDevicesForMappingChange).
    const deviceID vendorProductID = createVPId(device.vendorID, device.productID);
    _usageMapToInputEvent.erase(vendorProductID);
    _usageMapToInputRangeEvent.erase(vendorProductID);
    std::unordered_map<idNumber, FSDeviceInput> & buttons = _usageMapToInputEvent[vendorProductID];
    std::unordered_map<idNumber, std::vector<FSUSBElementInfoMap>> & ranges =
        _usageMapToInputRangeEvent[vendorProductID];
    const FSDeviceInput buttonInputs[] = {ButtonA,       ButtonB,      ButtonX,     ButtonY,     LeftShoulder,
                                          RightShoulder, ButtonSelect, ButtonStart, Axis1Button, Axis2Button};
    for (unsigned int index = 0; index < sizeof(buttonInputs) / sizeof(buttonInputs[0]); ++index)
        buttons[createIdForElement(index + 1, 0x09)] = buttonInputs[index];
    for (const Field & field : device.fields)
    {
        const minMaxNumber low = field.logicalMin;
        const minMaxNumber high = field.logicalMax;
        std::vector<FSUSBElementInfoMap> & element = ranges[field.elementID];
        switch ((getUsagePageForElement(field.elementID) << 16) | getUsageForElement(field.elementID))
        {
        case 0x10030:
            element.push_back(FSUSBElementInfoMap(low, high, XAxis, FSInputChanged));
            break;
        case 0x10031:
            element.push_back(FSUSBElementInfoMap(low, high, YAxis, FSInputChanged));
            break;
        case 0x10033:
            element.push_back(FSUSBElementInfoMap(low, high, XAxis2, FSInputChanged));
            break;
        case 0x10034:
            element.push_back(FSUSBElementInfoMap(low, high, YAxis2, FSInputChanged));
            break;
        case 0x10032:
            element.push_back(FSUSBElementInfoMap(low, high, CombinedTriggersReversed, FSInputChanged));
            break;
        case 0x10039:
            if (high - low == 7 && low > std::numeric_limits<minMaxNumber>::min() &&
                high < std::numeric_limits<minMaxNumber>::max())
            {
                // Diagonals count as the direction before them, clockwise,
                // as in FreeStick's other hat mappings.
                const FSDeviceInput directions[] = {DPadUp,   DPadUp,   DPadRight, DPadRight,
                                                    DPadDown, DPadDown, DPadLeft,  DPadLeft};
                for (minMaxNumber step = 0; step < 8; ++step)
                    element.push_back(FSUSBElementInfoMap(low + step, low + step, directions[step], FSInputPressed));
                element.push_back(
                    FSUSBElementInfoMap(std::numeric_limits<minMaxNumber>::min(), low - 1, LastValueUp, FSInputRest));
                element.push_back(
                    FSUSBElementInfoMap(high + 1, std::numeric_limits<minMaxNumber>::max(), LastValueUp, FSInputRest));
            }
            break;
        default:
            break;
        }
        if (element.empty())
            ranges.erase(field.elementID);
    }
}

void FSWebHIDJoystickDeviceManager::deviceRemoved(int handle)
{
    std::map<int, Device>::iterator found = _devices.find(handle);
    if (found == _devices.end())
        return;
    const idNumber deviceID = found->second.deviceID;
    const bool hidden = found->second.hidden;
    _devices.erase(found);
    if (!hidden)
        removeDevice(const_cast<FSBaseDevice *>(getDevice(deviceID)));
}

void FSWebHIDJoystickDeviceManager::inputReport(int handle, int reportID, const uint8_t * data, int length, double timeStamp)
{
    std::map<int, Device>::iterator found = _devices.find(handle);
    if (found == _devices.end())
        return;
    Device & device = found->second;
    // Hidden: no joystick, but presses still count for pairing.
    const FSUSBJoystick * joystick = device.hidden ? nullptr : getUSBJoystickDevice(device.deviceID);
    if (!joystick && !device.hidden)
        return;

    setSourceTimestamp(browserTimestamp(timeStamp, FSTimestampOSEvent));
    for (Field & field : device.fields)
    {
        if (field.reportID != reportID)
            continue;
        uint32_t raw = 0;
        if (!readField(data, length, field.bitOffset, field.bitSize, raw))
            continue;
        int64_t value = raw;
        if (field.isSigned && field.bitSize < 32 && (raw & (1u << (field.bitSize - 1))))
            value -= (1ll << field.bitSize);
        else if (field.isSigned && field.bitSize == 32)
            value = static_cast<int32_t>(raw);
        const physicalValueNumber current = static_cast<physicalValueNumber>(value);

        // Buttons and the hat switch, for pairing browser gamepads. The
        // first report counts only for a button already pressed.
        const idNumber page = field.elementID >> 16;
        if (page == 0x09 || field.elementID == 0x10039)
        {
            const bool changed = field.hasLast ? field.last != current
                                               : field.logicalMin == 0 && field.logicalMax == 1 && current != 0;
            if (changed)
            {
                const double now = emscripten_get_now();
                if (now != device.buttonChange)
                {
                    device.previousButtonChange = device.buttonChange;
                    device.buttonChange = now;
                }
            }
        }
        field.hasLast = true;
        field.last = current;
        if (!joystick)
            continue;

        FSUSBJoyStickInputElement * element =
            const_cast<FSUSBJoyStickInputElement *>(joystick->findInputElement(field.elementID));
        if (!element)
            continue;
        if (!field.seen)
        {
            // The first report gives the resting value: calibrate from it and
            // store it without an event, as the macOS backend's elements start
            // quietly. A button already pressed is still reported, because
            // some controllers send nothing until their first change.
            field.seen = true;
            element->recalibrate(current, element->getMinValue(), element->getMaxValue());
            const bool pressedButton = element->getMinValue() == 0 && element->getMaxValue() == 1 && current != 0;
            if (!pressedButton)
            {
                element->setValue(current);
                continue;
            }
        }
        if (element->getValue() != current)
            updateEvents(device.deviceID, element, current);
    }
    setSourceTimestamp(FSTimestamp());
}

// C entry points for the browser glue (freestick_webhid.js). They return -1
// when no manager is active.
extern "C"
{
    EMSCRIPTEN_KEEPALIVE uint8_t * freestick_webhid_buffer(int size)
    {
        FSWebHIDJoystickDeviceManager * manager = FSWebHIDJoystickDeviceManager::active();
        return manager ? manager->buffer(size) : nullptr;
    }

    EMSCRIPTEN_KEEPALIVE int freestick_webhid_device_added(int handle, int vendorID, int productID,
                                                           const char * productName,
                                                           const int32_t * items, int itemWords,
                                                           int forceFeedback, int xinputLayout)
    {
        FSWebHIDJoystickDeviceManager * manager = FSWebHIDJoystickDeviceManager::active();
        if (!manager)
            return -1;
        manager->deviceAdded(handle, static_cast<vendorIDType>(vendorID), static_cast<productIDType>(productID),
                             productName, items, itemWords, forceFeedback != 0, xinputLayout != 0);
        return 0;
    }

    EMSCRIPTEN_KEEPALIVE int freestick_webhid_device_removed(int handle)
    {
        FSWebHIDJoystickDeviceManager * manager = FSWebHIDJoystickDeviceManager::active();
        if (!manager)
            return -1;
        manager->deviceRemoved(handle);
        return 0;
    }

    EMSCRIPTEN_KEEPALIVE int freestick_webhid_input_report(int handle, int reportID, const uint8_t * data, int length,
                                                           double timeStamp)
    {
        FSWebHIDJoystickDeviceManager * manager = FSWebHIDJoystickDeviceManager::active();
        if (!manager)
            return -1;
        manager->inputReport(handle, reportID, data, length, timeStamp);
        return 0;
    }
}
