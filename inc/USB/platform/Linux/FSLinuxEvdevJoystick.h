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
#pragma once
#include "USB/common/FSUSBJoystick.h"
#include <string>

namespace freestick
{
    class FSLinuxRumble;

    /// A game controller read through Linux evdev (/dev/input/eventN): the
    /// events of its kernel driver (xpad, hid-playstation, the generic HID
    /// driver ...). Element IDs are the driver's event codes:
    /// keyElementID(EV_KEY code) and absElementID(EV_ABS code). No HID
    /// usages or raw reports: the values are the driver's. Used for
    /// controllers without a hidraw node (wired Xbox controllers) and for
    /// HID controllers whose hidraw node the user cannot read
    /// (isLimitedHIDView()).
    class FSLinuxEvdevJoystick : public FSUSBJoystick
    {
    public:
        /// productName: the kernel's device name, used when FreeStick has no
        /// name for the product. zIsTrigger: ABS_Z and ABS_RZ are the
        /// triggers (the gamepad layout), not the right stick.
        FSLinuxEvdevJoystick(idNumber joyStickID, vendorIDType vendorID, productIDType productID,
                             const std::string & productName, const FSLinuxRumble * rumble,
                             bool limitedHIDView, bool zIsTrigger);

        static idNumber keyElementID(unsigned int code) { return 0x10000u | code; }
        static idNumber absElementID(unsigned int code) { return 0x30000u | code; }
        static bool isKeyElementID(idNumber id) { return (id >> 16) == 1; }
        static unsigned int codeForElementID(idNumber id) { return id & 0xffffu; }

        /// A HID controller listed through evdev because its hidraw node
        /// could not be opened: a udev rule gives the full HID view.
        bool isLimitedHIDView() const { return _limitedHIDView; }

        void describe(FSDeviceCapabilities & capabilities) const override;
        void describeElement(const FSUSBJoyStickInputElement & element,
                             FSElementCapabilities & capabilities) const override;
        FSInfoSource getRawValueSource() const override { return FSInfoPlatform; }
        /// FreeStick maps the kernel's standard event codes itself.
        bool hasPlatformMapping() const override { return true; }

        void vibrate() const override;
        void stopVibrate() const override;
        unsigned int getVibrationSupport() const override;
        bool vibrateMotors(float weakMotor, float strongMotor, unsigned int durationMilliseconds) const override;

    private:
        const FSLinuxRumble * _rumble; // owned by the manager; outlives this joystick
        bool _limitedHIDView;
        bool _zIsTrigger;
    };
}
