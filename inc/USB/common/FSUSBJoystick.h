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

#pragma once
#include <string>
#include "FSUSBDevice.h"
#include "FSUSBJoyStickInputElement.h"
#include "common/FSCapabilities.h"
#include <map>
namespace freestick
{
typedef std::map<idNumber,FSUSBJoyStickInputElement > JoyStickElementMap ;
    /// What vibrateMotors() can set on a controller.
    enum FSVibrationSupport : unsigned int
    {
        FSVibrationNone = 0,
        FSVibrationStrength = 1,       ///< motor strength is used
        FSVibrationSeparateMotors = 2, ///< weak and strong motors are set separately; otherwise the stronger value is used
        FSVibrationDuration = 4,       ///< the duration is used
        FSVibrationStop = 8            ///< stopVibrate() ends it early
    };
    class FSUSBJoystick : public FSUSBDevice
    {
    private:
        unsigned int _numberOfButtons;
        unsigned int _numberOfAnlogSticks;
        unsigned int _numberOfDigitalSticks;
        bool        _forceFeedBackSupported;
    protected:
        JoyStickElementMap _inputElementMap;
        /// For backends that learn whether rumble works after the device is created.
        void setForceFeedbackSupport(bool supported) {_forceFeedBackSupported = supported;}

    protected:
        FSUSBJoystick();
        /// For describeElement: the element's ID, range (with rangeSource)
        /// and whether it has reported a value.
        static void describeElementValues(const FSUSBJoyStickInputElement & element, FSElementCapabilities & capabilities,
                                          FSInfoSource rangeSource);
        /// For describeElement, on backends whose element IDs are
        /// (usage page << 16) | usage: the HID usage (when usageSource is
        /// not FSInfoUnknown) and the kind it implies.
        static void describeHIDUsage(FSElementCapabilities & capabilities, FSInfoSource usageSource, FSInfoSource kindSource);
    public:

        ~FSUSBJoystick();
        FSUSBJoystick(idNumber joyStickID,
                      unsigned int numberOfButtons,
                      unsigned int numberOfAnlogSticks,
                      unsigned int numberOfDigitalSticks,
                      bool  forceFeedBackSupported,
                      vendorIDType vendorID,
                      productIDType productID);
        unsigned int getNumberOfButtons() const {return _numberOfButtons;}
        unsigned int getNumberOfAnlogSticks()const {return _numberOfAnlogSticks;}
        unsigned int getNumberOfDigitalSticks() const {return _numberOfDigitalSticks;}
        bool getForceFeedbackSupport() const {return _forceFeedBackSupported;}
        virtual void vibrate() const {}
        virtual void stopVibrate() const {}
        /// FSVibrationSupport flags; FSVibrationNone when vibrateMotors() does nothing.
        virtual unsigned int getVibrationSupport() const {return FSVibrationNone;}
        /// Rumbles the weak (high-frequency) and strong (low-frequency) motors,
        /// strengths 0 to 1, for durationMilliseconds. Replaces a vibration
        /// still running. Returns false if the controller cannot.
        virtual bool vibrateMotors(float weakMotor, float strongMotor, unsigned int durationMilliseconds) const
        {
            (void)weakMotor; (void)strongMotor; (void)durationMilliseconds;
            return false;
        }
        virtual FSDeviceType getClassType() const {return FSUSBJoystickType;}

        /// What this backend knows about the controller: the API, identity
        /// with sources, rumble, and where raw values come from. Element
        /// counts, logical inputs and the mapping source are filled in by the
        /// manager (IFSDeviceManager::getDeviceCapabilities). Backends
        /// override it to describe what their platform reports.
        virtual void describe(FSDeviceCapabilities & capabilities) const;
        /// What this backend knows about one of its elements: kind, range and
        /// HID usage, with sources. Logical inputs are filled in by the
        /// manager.
        virtual void describeElement(const FSUSBJoyStickInputElement & element, FSElementCapabilities & capabilities) const;
        /// The platform API names this controller's controls itself
        /// (GameController, XInput, Android, the browser's standard gamepad
        /// layout), so FreeStick's mapping tables and mapping providers do
        /// not apply to it.
        virtual bool hasPlatformMapping() const;
        /// Where element values come from: FSInfoHardware (the device's
        /// reports), FSInfoPlatform (values a platform API processed) or
        /// FSInfoUnknown (the backend reports no element values).
        virtual FSInfoSource getRawValueSource() const;

        void addInputElement(FSUSBJoyStickInputElement & element);
        JoyStickElementMap getElements() const  { return _inputElementMap; }
        std::vector<idNumber> getElementIds() const;
        const FSUSBJoyStickInputElement * findInputElement(idNumber id) const;
		JoyStickElementMap::const_iterator begin() const;
		JoyStickElementMap::const_iterator end() const ;
		JoyStickElementMap::iterator begin();
		JoyStickElementMap::iterator end();
    };
}

