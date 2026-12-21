/**************************************************************************
   Created by Alan Uthoff on 12/21/2026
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
#include "USB/platform/Linux/FSLinuxEvdevJoystick.h"
#include "USB/platform/Linux/FSLinuxHIDJoystick.h"
#include "USB/platform/Linux/FSLinuxRumble.h"
#include <linux/input.h>

using namespace freestick;

FSLinuxEvdevJoystick::FSLinuxEvdevJoystick(idNumber joyStickID, vendorIDType vendorID, productIDType productID,
                                           const std::string & productName, const FSLinuxRumble * rumble,
                                           bool limitedHIDView, bool zIsTrigger)
    : FSUSBJoystick(joyStickID, 0, 0, 0, rumble && rumble->available(), vendorID, productID), _rumble(rumble),
      _limitedHIDView(limitedHIDView), _zIsTrigger(zIsTrigger)
{
    if (_productIDFriendlyName == "unknown" && !productName.empty())
    {
        _productIDFriendlyName = linuxProductName(_vendorIDFriendlyName, productName);
        _friendlyName = _vendorIDFriendlyName + " " + _productIDFriendlyName;
    }
}

void FSLinuxEvdevJoystick::describe(FSDeviceCapabilities & capabilities) const
{
    FSUSBJoystick::describe(capabilities);
    capabilities.api = FSInputAPIEvdev;
    // The IDs come from the device (the kernel's input_id); the elements are
    // the kernel driver's events.
    capabilities.vendorIDSource = FSInfoHardware;
    capabilities.productIDSource = FSInfoHardware;
    capabilities.elementsSource = FSInfoPlatform;
}

void FSLinuxEvdevJoystick::describeElement(const FSUSBJoyStickInputElement & element,
                                           FSElementCapabilities & capabilities) const
{
    describeElementValues(element, capabilities, FSInfoPlatform);
    capabilities.kindSource = FSInfoPlatform;
    const unsigned int code = codeForElementID(element.getJoystickID());
    if (isKeyElementID(element.getJoystickID()))
    {
        capabilities.kind = FSElementButton;
        return;
    }
    if (code >= ABS_HAT0X && code <= ABS_HAT3Y)
        capabilities.kind = FSElementHat;
    else if (code == ABS_GAS || code == ABS_BRAKE || (_zIsTrigger && (code == ABS_Z || code == ABS_RZ)))
        capabilities.kind = FSElementTrigger;
    else
        capabilities.kind = FSElementAxis;
}

void FSLinuxEvdevJoystick::vibrate() const
{
    if (_rumble)
        _rumble->play(1.0f, 1.0f, 2000);
}

void FSLinuxEvdevJoystick::stopVibrate() const
{
    if (_rumble)
        _rumble->stop();
}

unsigned int FSLinuxEvdevJoystick::getVibrationSupport() const
{
    return linuxVibrationSupport(_rumble);
}

bool FSLinuxEvdevJoystick::vibrateMotors(float weakMotor, float strongMotor, unsigned int durationMilliseconds) const
{
    return _rumble && _rumble->play(weakMotor, strongMotor, durationMilliseconds);
}
