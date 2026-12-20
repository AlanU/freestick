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
#include "USB/platform/Web/FSWebGamepadJoystick.h"
#include "USB/platform/Web/FSWebHIDJoystickDeviceManager.h"
#include "USB/platform/Web/FSWebGamepadJoystickDeviceManager.h"
#include <algorithm>
#include <emscripten.h>

using namespace freestick;

namespace
{
    // The same length as the other backends' rumble pattern.
    const int rumbleMilliseconds = 2000;
    double strength(float value) { return std::min(1.0f, std::max(0.0f, value)); }
}

FSWebGamepadJoystick::FSWebGamepadJoystick(idNumber joyStickID, int handle, bool identified,
                                           vendorIDType vendorID, productIDType productID,
                                           const std::string & name, bool standardMapping,
                                           unsigned int buttonCount, unsigned int axisCount,
                                           bool forceFeedback)
    : FSUSBJoystick(joyStickID, buttonCount, axisCount / 2, 0, forceFeedback, vendorID, productID),
      _handle(handle), _identified(identified), _standardMapping(standardMapping)
{
    // Names the vendor table does not know stay empty rather than "unknown".
    if (!identified || _vendorIDFriendlyName == "unknown")
        _vendorIDFriendlyName.clear();
    if (!name.empty())
        _productIDFriendlyName = name;
    else if (_productIDFriendlyName == "unknown")
        _productIDFriendlyName.clear();
    _friendlyName = _vendorIDFriendlyName.empty()
                        ? _productIDFriendlyName
                        : _vendorIDFriendlyName + " " + _productIDFriendlyName;
}

void FSWebGamepadJoystick::describe(FSDeviceCapabilities & capabilities) const
{
    FSUSBJoystick::describe(capabilities);
    capabilities.api = FSInputAPIWebGamepad;
    // IDs from the browser's gamepad ID, or from the paired WebHID controller.
    const FSInfoSource idSource = _identified ? FSInfoPlatform : (_pairedIDs ? FSInfoHardware : FSInfoUnknown);
    capabilities.vendorIDSource = idSource;
    capabilities.productIDSource = idSource;
    capabilities.elementsSource = FSInfoPlatform;
}

void FSWebGamepadJoystick::describeElement(const FSUSBJoyStickInputElement & element,
                                           FSElementCapabilities & capabilities) const
{
    describeElementValues(element, capabilities, FSInfoPlatform);
    const idNumber id = element.getJoystickID();
    typedef FSWebGamepadJoystickDeviceManager Manager;
    if (id >= Manager::OtherAxis || (id >= Manager::StandardAxis && id < Manager::OtherButton))
        capabilities.kind = FSElementAxis;
    else if (FS_isTrigger(Manager::standardInput(id)))
        capabilities.kind = FSElementTrigger;
    else
        capabilities.kind = FSElementButton;
    capabilities.kindSource = FSInfoPlatform;
}

bool FSWebGamepadJoystick::setPairedIDs(vendorIDType vendorID, productIDType productID)
{
    if (_identified || (_pairedIDs && _vendorID == vendorID && _productID == productID))
        return false;
    _pairedIDs = true;
    _vendorID = vendorID;
    _productID = productID;
    _vendorIDFriendlyName = getFrendlyVendorNameFromID(vendorID);
    if (_vendorIDFriendlyName == "unknown")
        _vendorIDFriendlyName.clear();
    return true;
}

bool FSWebGamepadJoystick::setReplacedHIDView(const FSWebHIDJoystickDeviceManager * manager, int handle,
                                              idNumber listedID)
{
    if (!manager || handle == 0)
    {
        manager = nullptr;
        handle = 0;
        listedID = 0;
    }
    if (manager == _replacedManager && handle == _replacedHandle && listedID == _replacedID)
        return false;
    _replacedManager = manager;
    _replacedHandle = handle;
    _replacedID = listedID;
    return true;
}

bool FSWebGamepadJoystick::getReplacedHIDElement(FSDeviceInput input, FSWebHIDElementInfo & info) const
{
    return _replacedManager && _replacedManager->findElement(_replacedHandle, input, info);
}

bool FSWebGamepadJoystick::clearPairedIDs()
{
    if (!_pairedIDs)
        return false;
    _pairedIDs = false;
    _vendorID = 0;
    _productID = 0;
    _vendorIDFriendlyName.clear();
    return true;
}

void FSWebGamepadJoystick::vibrate() const
{
    if (getForceFeedbackSupport())
        EM_ASM({ Module['freestickGamepad']['vibrate']($0, $1); }, _handle, rumbleMilliseconds);
}

unsigned int FSWebGamepadJoystick::getVibrationSupport() const
{
    return getForceFeedbackSupport()
               ? FSVibrationStrength | FSVibrationSeparateMotors | FSVibrationDuration | FSVibrationStop
               : FSVibrationNone;
}

bool FSWebGamepadJoystick::vibrateMotors(float weakMotor, float strongMotor,
                                         unsigned int durationMilliseconds) const
{
    if (durationMilliseconds == 0 || !getForceFeedbackSupport())
        return false;
    EM_ASM({ Module['freestickGamepad']['vibrate']($0, $1, $2, $3); }, _handle, durationMilliseconds,
           strength(weakMotor), strength(strongMotor));
    return true;
}

void FSWebGamepadJoystick::stopVibrate() const
{
    if (getForceFeedbackSupport())
        EM_ASM({ Module['freestickGamepad']['vibrate']($0, 0); }, _handle);
}
