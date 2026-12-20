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
    class FSWebHIDJoystickDeviceManager;
    struct FSWebHIDElementInfo;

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
        /// The Gamepad API's dual rumble: both motors, a duration and a stop
        /// (browsers may cap the duration; Chrome plays at most 5 seconds).
        unsigned int getVibrationSupport() const override;
        bool vibrateMotors(float weakMotor, float strongMotor, unsigned int durationMilliseconds) const override;

        int getHandle() const { return _handle; }

        /// Whether the controller has vendor and product IDs: from the
        /// browser, or from the WebHID controller it is paired with.
        bool hasUSBIDs() const { return _identified || _pairedIDs; }

        /// IDs of the WebHID controller this gamepad is paired with, for a
        /// gamepad the browser gave no IDs (Chrome and Edge give none for
        /// XInput controllers); the vendor name comes from FreeStick's vendor
        /// table. clearPairedIDs() removes them. Returns true when the IDs
        /// changed. Ignored for a gamepad with IDs from the browser.
        bool setPairedIDs(vendorIDType vendorID, productIDType productID);
        bool clearPairedIDs();

        /// The WebHID view of the same controller that this gamepad replaces
        /// (Windows' XInput HID view, hidden once they are paired): its
        /// manager, handle, and the device ID it had while listed. A null
        /// manager or handle 0 removes it. Returns true when it changed.
        bool setReplacedHIDView(const FSWebHIDJoystickDeviceManager * manager, int handle, idNumber listedID);
        /// The device ID the replaced WebHID view had while listed; 0 for
        /// none. Values seen on it can carry over to this gamepad.
        idNumber getReplacedDeviceID() const { return _replacedID; }
        /// The replaced WebHID view's report field for input: its element
        /// ID, logical range and last raw value, which the Gamepad API does
        /// not give. False without a replaced view or such a field.
        bool getReplacedHIDElement(FSDeviceInput input, FSWebHIDElementInfo & info) const;

        /// Whether the browser's standard gamepad mapping applies.
        bool usesStandardMapping() const { return _standardMapping; }

        /// Whether this controller is also listed through WebHID (see
        /// FSWebGamepadJoystickDeviceManager::reconcile()).
        enum HIDListing
        {
            NotListedThroughHID,   ///< no open WebHID controller can be this one
            MayBeListedThroughHID, ///< an open WebHID controller may be this one
            ListedThroughHID       ///< paired: the same controller is listed through WebHID
        };
        HIDListing getHIDListing() const { return _listing; }
        void setHIDListing(HIDListing listing) { _listing = listing; }
        /// True when an open WebHID controller may be this one and the two
        /// have not been told apart yet.
        bool mayDuplicateHIDDevice() const { return _listing == MayBeListedThroughHID; }

        /// True when the browser offers vibration but cannot tell whether the
        /// controller has rumble motors: browsers offer it for every
        /// controller they read through XInput on Windows (an F310 has no
        /// motors), and give no IDs to look the controller up by.
        /// getForceFeedbackSupport() still reports the browser's offer.
        bool isRumbleUnconfirmed() const { return _rumbleUnconfirmed; }
        void setRumbleUnconfirmed(bool unconfirmed) { _rumbleUnconfirmed = unconfirmed; }

        /// Gamepad API: buttons and axes as the browser lists them, with
        /// processed values and no HID usages. With the standard mapping
        /// the browser has mapped the controller.
        void describe(FSDeviceCapabilities & capabilities) const override;
        void describeElement(const FSUSBJoyStickInputElement & element,
                             FSElementCapabilities & capabilities) const override;
        bool hasPlatformMapping() const override { return _standardMapping; }
        FSInfoSource getRawValueSource() const override { return FSInfoPlatform; }

    private:
        int _handle;
        bool _identified;
        bool _standardMapping;
        HIDListing _listing = NotListedThroughHID;
        bool _rumbleUnconfirmed = false;
        bool _pairedIDs = false;
        const FSWebHIDJoystickDeviceManager * _replacedManager = nullptr;
        int _replacedHandle = 0;
        idNumber _replacedID = 0;
    };
}
