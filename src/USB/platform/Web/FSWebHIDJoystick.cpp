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
#include "USB/platform/Web/FSWebHIDJoystick.h"
#include <algorithm>
#include <emscripten.h>

using namespace freestick;

namespace
{
    // The same length as the GameController backend's haptic pattern.
    const int rumbleMilliseconds = 2000;
    const unsigned int dualRumble =
        FSVibrationStrength | FSVibrationSeparateMotors | FSVibrationDuration | FSVibrationStop;
    double strength(float value) { return std::min(1.0f, std::max(0.0f, value)); }
}

FSWebHIDJoystick::FSWebHIDJoystick(idNumber joyStickID, int handle, vendorIDType vendorID,
                                   productIDType productID, const std::string & productName,
                                   bool forceFeedback)
    : FSUSBJoystick(joyStickID, 0, 0, 0, forceFeedback, vendorID, productID), _handle(handle),
      _browserRumble(forceFeedback)
{
    if (_productIDFriendlyName == "unknown" && !productName.empty())
    {
        _productIDFriendlyName = productName;
        _friendlyName = _vendorIDFriendlyName + " " + _productIDFriendlyName;
    }
}

void FSWebHIDJoystick::describe(FSDeviceCapabilities & capabilities) const
{
    FSUSBJoystick::describe(capabilities);
    capabilities.api = FSInputAPIWebHID;
    capabilities.vendorIDSource = FSInfoHardware;
    capabilities.productIDSource = FSInfoHardware;
    capabilities.elementsSource = FSInfoHardware;   // the HID report descriptor
}

void FSWebHIDJoystick::describeElement(const FSUSBJoyStickInputElement & element,
                                       FSElementCapabilities & capabilities) const
{
    // Element IDs are (usage page << 16) | usage from the report descriptor.
    describeElementValues(element, capabilities, FSInfoHardware);
    describeHIDUsage(capabilities, FSInfoHardware, FSInfoHardware);
}

void FSWebHIDJoystick::setRumbleGamepad(int gamepadHandle)
{
    _rumbleGamepad = gamepadHandle;
    setForceFeedbackSupport(_browserRumble || gamepadHandle != 0);
}

void FSWebHIDJoystick::vibrate() const
{
    if (_rumbleGamepad != 0)
        EM_ASM({ if (Module['freestickGamepad']) Module['freestickGamepad']['vibrate']($0, $1); },
               _rumbleGamepad, rumbleMilliseconds);
    else if (_browserRumble)
        EM_ASM({ Module['freestickWebHID']['vibrate']($0, $1); }, _handle, rumbleMilliseconds);
}

unsigned int FSWebHIDJoystick::getVibrationSupport() const
{
    return getForceFeedbackSupport() ? dualRumble : FSVibrationNone;
}

bool FSWebHIDJoystick::vibrateMotors(float weakMotor, float strongMotor,
                                     unsigned int durationMilliseconds) const
{
    if (durationMilliseconds == 0 || !getForceFeedbackSupport())
        return false;
    if (_rumbleGamepad != 0)
        EM_ASM({ if (Module['freestickGamepad']) Module['freestickGamepad']['vibrate']($0, $1, $2, $3); },
               _rumbleGamepad, durationMilliseconds, strength(weakMotor), strength(strongMotor));
    else
        EM_ASM({ Module['freestickWebHID']['vibrate']($0, $1, $2, $3); }, _handle,
               durationMilliseconds, strength(weakMotor), strength(strongMotor));
    return true;
}

void FSWebHIDJoystick::stopVibrate() const
{
    if (_rumbleGamepad != 0)
        EM_ASM({ if (Module['freestickGamepad']) Module['freestickGamepad']['vibrate']($0, 0); },
               _rumbleGamepad);
    else if (_browserRumble)
        EM_ASM({ Module['freestickWebHID']['vibrate']($0, 0); }, _handle);
}
