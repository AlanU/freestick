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
    /// A HID game controller opened through the browser's WebHID API.
    /// Rumble goes through the browser's Gamepad API (vibrationActuator),
    /// which the browser offers only for controllers it can drive.
    class FSWebHIDJoystick : public FSUSBJoystick
    {
    public:
        /// handle: the browser glue's ID for the device. forceFeedback: the
        /// glue expects the browser to be able to vibrate it.
        FSWebHIDJoystick(idNumber joyStickID, int handle, vendorIDType vendorID, productIDType productID,
                         const std::string & productName, bool forceFeedback);
        /// Plays a two-second dual rumble. The browser shows a controller to
        /// the page only after one of its buttons is pressed; before that,
        /// the glue logs a warning and nothing plays.
        void vibrate() const override;
        void stopVibrate() const override;
        /// The Gamepad API's dual rumble: both motors, a duration and a stop
        /// (browsers may cap the duration; Chrome plays at most 5 seconds).
        unsigned int getVibrationSupport() const override;
        bool vibrateMotors(float weakMotor, float strongMotor, unsigned int durationMilliseconds) const override;

        /// Rumble through this browser gamepad (the Gamepad API glue's
        /// handle): the same controller, paired by
        /// FSWebGamepadJoystickDeviceManager when the browser gives it no
        /// IDs. 0 goes back to the glue's own match by IDs.
        void setRumbleGamepad(int gamepadHandle);

        /// Windows' HID view of a controller it reads through XInput (one
        /// shared trigger axis, no Guide button), mapped by its layout. The
        /// browser's Gamepad API gives the full controller once one of its
        /// buttons is pressed, and the view is hidden while paired with it.
        bool hasXInputLayout() const { return _xinputLayout; }
        void setXInputLayout(bool xinputLayout) { _xinputLayout = xinputLayout; }

        /// WebHID: IDs, elements, usages and raw values from the device's
        /// HID reports, as the browser passes them on.
        void describe(FSDeviceCapabilities & capabilities) const override;
        void describeElement(const FSUSBJoyStickInputElement & element,
                             FSElementCapabilities & capabilities) const override;
        FSInfoSource getRawValueSource() const override { return FSInfoHardware; }

    private:
        int _handle;
        bool _browserRumble;
        int _rumbleGamepad = 0;
        bool _xinputLayout = false;
    };
}
