/**************************************************************************
   Created by Alan Uthoff on 12/20/2026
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

    /// A HID game controller read through Linux hidraw (/dev/hidrawN): IDs,
    /// elements, usages and raw values from the device's own HID report
    /// descriptor and input reports, as on macOS IOHID and WebHID. Rumble
    /// goes through the controller's evdev node (FSLinuxRumble), when the
    /// kernel driver offers it.
    class FSLinuxHIDJoystick : public FSUSBJoystick
    {
    public:
        /// productName: the kernel's HID name (HID_NAME), used when FreeStick
        /// has no name for the product.
        FSLinuxHIDJoystick(idNumber joyStickID, vendorIDType vendorID, productIDType productID,
                           const std::string & productName, const FSLinuxRumble * rumble);

        void describe(FSDeviceCapabilities & capabilities) const override;
        void describeElement(const FSUSBJoyStickInputElement & element,
                             FSElementCapabilities & capabilities) const override;
        FSInfoSource getRawValueSource() const override { return FSInfoHardware; }

        void vibrate() const override;
        void stopVibrate() const override;
        unsigned int getVibrationSupport() const override;
        bool vibrateMotors(float weakMotor, float strongMotor, unsigned int durationMilliseconds) const override;

    private:
        const FSLinuxRumble * _rumble; // owned by the manager; outlives this joystick
    };

    /// Shared by the Linux joysticks: FSVibration* flags for evdev rumble.
    unsigned int linuxVibrationSupport(const FSLinuxRumble * rumble);

    /// The kernel's device name without the vendor name it starts with
    /// (HID names often repeat it: "Logitech Logitech Dual Action"), so that
    /// FreeStick's "vendor product" name does not repeat it again.
    std::string linuxProductName(const std::string & vendorName, const std::string & kernelName);
}
