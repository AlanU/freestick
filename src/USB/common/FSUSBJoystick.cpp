/**************************************************************************
Created by Alan Uthoff on 10/13/2013
Copyright (C) 2013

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

#include "USB/common/FSUSBJoystick.h"
using namespace freestick;
FSUSBJoystick::FSUSBJoystick()
{
}

FSUSBJoystick::~FSUSBJoystick()
{

}
FSUSBJoystick::FSUSBJoystick(idNumber joyStickID,
                             unsigned int numberOfButtons,
                             unsigned int numberOfAnlogSticks,
                             unsigned int numberOfDigitalSticks,
                             bool  forceFeedBackSupported,
                             vendorIDType vendorID,
                             productIDType productID):FSUSBDevice(joyStickID,
                                                         vendorID,
                                                         productID)
{
    _numberOfButtons = numberOfButtons;
    _numberOfAnlogSticks = numberOfAnlogSticks;
    _numberOfDigitalSticks = numberOfDigitalSticks;
    _forceFeedBackSupported = forceFeedBackSupported;
}


void FSUSBJoystick::addInputElement(FSUSBJoyStickInputElement & element)
{
    if(_inputElementMap.find(element.getJoystickID()) == _inputElementMap.end())
        _inputElementMap[element.getJoystickID()] = element;
}
const FSUSBJoyStickInputElement * FSUSBJoystick::findInputElement(idNumber id) const
{
	for (auto &itr : _inputElementMap)
	{
		if (itr.first == id)
			return &(itr.second);
	}
	return nullptr;
}

std::vector<idNumber> FSUSBJoystick::getElementIds() const
{
    std::vector<idNumber > elementKeys;
	elementKeys.reserve(_inputElementMap.size());
	JoyStickElementMap::const_iterator itr = _inputElementMap.begin();
    while(itr != _inputElementMap.end())
    {
        elementKeys.push_back(itr->first);
        ++itr;
    }
    return elementKeys;
}

JoyStickElementMap::const_iterator FSUSBJoystick::begin() const
{
	return _inputElementMap.begin(); //FSUSBJoystick::const_iterator (&_inputElementMap, _inputElementMap.begin()->first);
}
JoyStickElementMap::const_iterator FSUSBJoystick::end() const
{
	return  _inputElementMap.end();//FSUSBJoystick::const_iterator(&_inputElementMap, _inputElementMap.end()->first);
}

JoyStickElementMap::iterator FSUSBJoystick::begin()
{
	return  _inputElementMap.begin();//FSUSBJoystick::iterator(&_inputElementMap, _inputElementMap.begin()->first);
}
JoyStickElementMap::iterator FSUSBJoystick::end()
{
	return  _inputElementMap.end();// FSUSBJoystick::iterator(&_inputElementMap, _inputElementMap.end()->first);

}

// The backends below are described by their class type. Backends that need
// more (the web and Android) override describe and describeElement.

FSInfoSource FSUSBJoystick::getRawValueSource() const
{
    switch(getClassType())
    {
    case FSUSBMACOSXJoystickType:
        return FSInfoHardware;    // IOHID values from the device's reports
    case FSDirectInputJoystickType:
    case FSXInputJoystickType:
        return FSInfoPlatform;    // values the driver or XInput processed
    default:
        return FSInfoUnknown;     // GameController and Android report processed values only
    }
}

bool FSUSBJoystick::hasPlatformMapping() const
{
    switch(getClassType())
    {
    case FSMFIJoystickType:
    case FSXInputJoystickType:
    case FSAndroidJoystickType:
        return true;
    default:
        return false;
    }
}

void FSUSBJoystick::describe(FSDeviceCapabilities & capabilities) const
{
    capabilities.deviceID = getJoystickID();
    capabilities.vendorID = getVendorID();
    capabilities.productID = getProductID();
    FSInfoSource idSource = FSInfoHardware;
    switch(getClassType())
    {
    case FSUSBMACOSXJoystickType:
        capabilities.api = FSInputAPIIOHID;
        capabilities.elementsSource = FSInfoHardware;   // the HID report descriptor
        break;
    case FSMFIJoystickType:
        capabilities.api = FSInputAPIGameController;
        capabilities.elementsSource = FSInfoPlatform;
        // Apple vendor ID 123, product ID 123: FreeStick's stand-in when the
        // platform gives no IDs (always on iOS and tvOS).
        if(getVendorID() == 123 && getProductID() == 123)
            idSource = FSInfoSubstitute;
        break;
    case FSXInputJoystickType:
        capabilities.api = FSInputAPIXInput;
        capabilities.elementsSource = FSInfoPlatform;
        idSource = FSInfoSubstitute;   // XInput gives no IDs; FreeStick reports the Xbox 360 controller's
        break;
    case FSDirectInputJoystickType:
        capabilities.api = FSInputAPIDirectInput;
        capabilities.elementsSource = FSInfoPlatform;
        break;
    case FSAndroidJoystickType:
        capabilities.api = FSInputAPIAndroid;
        capabilities.elementsSource = FSInfoPlatform;
        break;
    default:
        capabilities.api = FSInputAPIUnknown;
        capabilities.elementsSource = FSInfoUnknown;
        idSource = FSInfoUnknown;
        break;
    }
    // Android keeps 0xffffffff (unsigned -1) when the platform has no ID.
    capabilities.vendorIDSource = getVendorID() == 0xffffffffu ? FSInfoUnknown : idSource;
    capabilities.productIDSource = getProductID() == 0xffffffffu ? FSInfoUnknown : idSource;

    // FreeStick names a vendor or product it does not know "unknown".
    static const std::string unknownName = "unknown";
    capabilities.vendorName = getVendorFriendlyName();
    capabilities.productName = getProductFrendlyName();
    if(capabilities.vendorName == unknownName)
        capabilities.vendorName.clear();
    if(capabilities.productName == unknownName)
        capabilities.productName.clear();
    capabilities.vendorNameSource = capabilities.vendorName.empty() ? FSInfoUnknown : FSInfoPlatform;
    capabilities.productNameSource = capabilities.productName.empty() ? FSInfoUnknown : FSInfoPlatform;
    capabilities.name = GetFrendlyName();

    capabilities.forceFeedback = getForceFeedbackSupport();
    capabilities.vibrationSupport = getVibrationSupport();
    capabilities.rawValueSource = getRawValueSource();
    capabilities.mappingSource = hasPlatformMapping() ? FSMappingPlatform : FSMappingNone;
}

namespace
{
    // The kind of a control from its HID usage (HID Usage Tables:
    // Generic Desktop page 0x01, Simulation Controls 0x02, Button 0x09).
    FSElementKind kindFromHIDUsage(uint16_t usagePage, uint16_t usage, minMaxNumber min, minMaxNumber max)
    {
        if(usagePage == 0x09)
            return FSElementButton;
        if(usagePage == 0x01)
        {
            if(usage == 0x39)
                return FSElementHat;
            if(usage >= 0x30 && usage <= 0x38)   // X, Y, Z, Rx, Ry, Rz, Slider, Dial, Wheel
                return FSElementAxis;
            if(usage >= 0x90 && usage <= 0x93)   // D-pad up, down, right, left
                return FSElementButton;
        }
        if(usagePage == 0x02)
            return FSElementAxis;
        if(min == 0 && max == 1)
            return FSElementButton;
        return FSElementUnknown;
    }
}

void FSUSBJoystick::describeElementValues(const FSUSBJoyStickInputElement & element, FSElementCapabilities & capabilities,
                                          FSInfoSource rangeSource)
{
    capabilities.elementID = element.getJoystickID();
    capabilities.minimum = element.getMinValue();
    capabilities.maximum = element.getMaxValue();
    capabilities.rangeSource = rangeSource;
    // isIntialized does not change the element.
    capabilities.hasReportedValue = const_cast<FSUSBJoyStickInputElement &>(element).isIntialized();
}

void FSUSBJoystick::describeHIDUsage(FSElementCapabilities & capabilities, FSInfoSource usageSource, FSInfoSource kindSource)
{
    const uint16_t usagePage = static_cast<uint16_t>(capabilities.elementID >> 16);
    const uint16_t usage = static_cast<uint16_t>(capabilities.elementID & 0xffff);
    if(usageSource != FSInfoUnknown)
    {
        capabilities.usagePage = usagePage;
        capabilities.usage = usage;
    }
    capabilities.usageSource = usageSource;
    capabilities.kind = kindFromHIDUsage(usagePage, usage, capabilities.minimum, capabilities.maximum);
    capabilities.kindSource = capabilities.kind == FSElementUnknown ? FSInfoUnknown : kindSource;
}

void FSUSBJoystick::describeElement(const FSUSBJoyStickInputElement & element, FSElementCapabilities & capabilities) const
{
    // Element IDs are (usage page << 16) | usage on these backends. On IOHID
    // they are the device's HID usages; DirectInput reports the usages its
    // driver gives; GameController and XInput elements use the same layout
    // as stand-ins, not usages the device reported.
    switch(getClassType())
    {
    case FSUSBMACOSXJoystickType:
        describeElementValues(element, capabilities, FSInfoHardware);
        describeHIDUsage(capabilities, FSInfoHardware, FSInfoHardware);
        break;
    case FSDirectInputJoystickType:
        describeElementValues(element, capabilities, FSInfoPlatform);
        describeHIDUsage(capabilities, FSInfoPlatform, FSInfoPlatform);
        break;
    case FSMFIJoystickType:
    case FSXInputJoystickType:
        describeElementValues(element, capabilities, FSInfoPlatform);
        describeHIDUsage(capabilities, FSInfoUnknown, FSInfoPlatform);
        break;
    default:
        describeElementValues(element, capabilities, FSInfoUnknown);
        break;
    }
}
