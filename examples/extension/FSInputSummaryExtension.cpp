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
#include "FSInputSummaryExtension.h"

using namespace freestick;

namespace
{
    const unsigned int listenedEvents = FS_JOYSTICK_CONNECTED_EVENT | FS_JOYSTICK_DISCONNECT_EVENT | FS_BUTTON_EVENT |
                                        FS_AXIS_EVENT | FS_TRIGGER_EVENT | FS_UNKNOWN_EVENT;

    const char * apiName(FSInputAPI api)
    {
        switch (api)
        {
        case FSInputAPIIOHID: return "IOHID";
        case FSInputAPIGameController: return "GameController";
        case FSInputAPIXInput: return "XInput";
        case FSInputAPIDirectInput: return "DirectInput";
        case FSInputAPIAndroid: return "Android";
        case FSInputAPIWebHID: return "WebHID";
        case FSInputAPIWebGamepad: return "Gamepad API";
        default: return "unknown";
        }
    }

    const char * sourceName(FSInfoSource source)
    {
        switch (source)
        {
        case FSInfoHardware: return "device";
        case FSInfoPlatform: return "platform";
        case FSInfoMapping: return "mapping";
        case FSInfoObserved: return "observed";
        case FSInfoSubstitute: return "substitute";
        default: return "unknown";
        }
    }

    const char * mappingName(FSMappingSource source)
    {
        switch (source)
        {
        case FSMappingApplication: return "application";
        case FSMappingBuiltIn: return "built in";
        case FSMappingPlatform: return "platform";
        case FSMappingProvider: return "provider";
        default: return "none";
        }
    }
}

FSInputSummaryExtension::FSInputSummaryExtension(std::ostream & out) : _out(out), _manager(NULL)
{
}

bool FSInputSummaryExtension::attach(IFSDeviceManager & manager)
{
    _manager = &manager;
    // A new listener receives a connect event for each controller already
    // connected, so those are summarized too.
    manager.ListenForAllJoysticksForEventTypes(listenedEvents, *this);
    manager.addRawInputListener(*this);
    return true;
}

void FSInputSummaryExtension::detach(IFSDeviceManager & manager)
{
    manager.removeRawInputListener(*this);
    manager.UnListenForAllJoysticksForEventTypes(listenedEvents, *this);
    _devices.clear();
    _manager = NULL;
}

FSInputSummaryExtension::Counts * FSInputSummaryExtension::find(idNumber deviceID)
{
    for (Counts & counts : _devices)
        if (counts.deviceID == deviceID)
            return &counts;
    return NULL;
}

const FSInputSummaryExtension::Counts * FSInputSummaryExtension::find(idNumber deviceID) const
{
    return const_cast<FSInputSummaryExtension *>(this)->find(deviceID);
}

unsigned long FSInputSummaryExtension::getRawCount(idNumber deviceID) const
{
    const Counts * counts = find(deviceID);
    return counts != NULL ? counts->raw : 0;
}

unsigned long FSInputSummaryExtension::getInputCount(idNumber deviceID) const
{
    const Counts * counts = find(deviceID);
    return counts != NULL ? counts->inputs : 0;
}

void FSInputSummaryExtension::countInput(idNumber deviceID)
{
    Counts * counts = find(deviceID);
    if (counts != NULL)
        ++counts->inputs;
}

void FSInputSummaryExtension::onRawInput(const FSRawInputEvent & event)
{
    Counts * counts = find(event.deviceID);
    if (counts != NULL)
        ++counts->raw;
}

void FSInputSummaryExtension::onConnect(FSBaseEvent event)
{
    if (find(event.getDeviceID()) != NULL)
        return;
    Counts counts = {event.getDeviceID(), 0, 0};
    _devices.push_back(counts);
    printCapabilities(event.getDeviceID());
}

void FSInputSummaryExtension::onDisconnect(FSBaseEvent event)
{
    for (size_t index = 0; index < _devices.size(); ++index)
    {
        if (_devices[index].deviceID != event.getDeviceID())
            continue;
        _out << "Controller " << event.getDeviceID() << " disconnected after " << _devices[index].raw
             << " raw values and " << _devices[index].inputs << " inputs\n";
        _devices.erase(_devices.begin() + static_cast<long>(index));
        return;
    }
}

void FSInputSummaryExtension::printCapabilities(idNumber deviceID)
{
    FSDeviceCapabilities device;
    if (_manager == NULL || !_manager->getDeviceCapabilities(deviceID, device))
        return;
    _out << "Controller " << deviceID << ": " << (device.name.empty() ? "(no name)" : device.name.c_str()) << "\n";
    _out << "  API " << apiName(device.api) << ", vendor " << device.vendorID << " product " << device.productID
         << " (IDs from " << sourceName(device.vendorIDSource) << ")\n";
    _out << "  " << device.buttonCount << " buttons, " << device.axisCount << " axes, " << device.hatCount
         << " hats, " << device.triggerCount << " triggers, " << device.unknownCount << " other elements"
         << " (elements from " << sourceName(device.elementsSource) << ")\n";
    _out << "  mapping " << mappingName(device.mappingSource) << ", " << device.inputs.size()
         << " mapped inputs, raw values from " << sourceName(device.rawValueSource)
         << (device.forceFeedback ? ", rumble" : "") << "\n";
}
