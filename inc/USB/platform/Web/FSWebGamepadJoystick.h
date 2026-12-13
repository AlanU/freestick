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
#pragma once
#include "USB/common/FSUSBJoystick.h"
#include <string>

namespace freestick
{
    /// A controller seen through the browser's Gamepad API. The browser
    /// reports processed button and axis values, not HID reports, so this
    /// joystick has no HID usages and no raw hardware values.
    class FSWebGamepadJoystick : public FSUSBJoystick
    {
    public:
        /// handle: the browser glue's ID for this connection. identified:
        /// the browser's gamepad ID named a vendor and product ID (Chrome,
        /// Edge and Firefox do; others may not), otherwise both are 0.
        /// standardMapping: the browser maps the controller to its standard
        /// gamepad layout. forceFeedback: the browser offers vibration.
        FSWebGamepadJoystick(idNumber joyStickID, int handle, bool identified, vendorIDType vendorID,
                             productIDType productID, const std::string & name, bool standardMapping,
                             unsigned int buttonCount, unsigned int axisCount, bool forceFeedback);

        /// Plays a two-second dual rumble through the Gamepad API.
        void vibrate() const override;
        void stopVibrate() const override;

        int getHandle() const { return _handle; }

        /// Whether the vendor and product IDs came from the browser.
        bool hasUSBIDs() const { return _identified; }

        /// Whether the browser's standard gamepad mapping applies.
        bool usesStandardMapping() const { return _standardMapping; }

        /// True when a WebHID controller with the same vendor and product ID
        /// is open and the two cannot be told apart, so this controller may
        /// also be listed through WebHID.
        bool mayDuplicateHIDDevice() const { return _mayDuplicate; }
        void setMayDuplicateHIDDevice(bool value) { _mayDuplicate = value; }

    private:
        int _handle;
        bool _identified;
        bool _standardMapping;
        bool _mayDuplicate = false;
    };
}
