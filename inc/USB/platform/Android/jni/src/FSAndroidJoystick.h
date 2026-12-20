/**************************************************************************
Created by Alan Uthoff on 10/8/2013
Copyright (C) 2013.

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
#include "USB/common/FSUSBJoystickDeviceManager.h"
#include "FSJNI_Wrapper.h"
#include <jni.h>
namespace freestick
{
    class FSAndroidJoystick : public FSUSBJoystick
    {
        private:
            int _androidDeviceID;
            unsigned int _elementCount = 0;
            unsigned int _motorCount = 0; // Altered (2026-12): vibration motors
            void addElement(idNumber id, minMaxNumber min, minMaxNumber max);
        protected:
            FSAndroidJoystick();
        public:
            // Altered (2026-12): Android key codes and axis codes overlap, so
            // axis elements use IDs from MotionElementBase upward.
            static const idNumber MotionElementBase = 0x10000;
            static idNumber keyElementID(int keyCode) { return static_cast<idNumber>(keyCode); }
            static idNumber motionElementID(int axis) { return MotionElementBase + static_cast<idNumber>(axis); }
            static bool isMotionElementID(idNumber id) { return id >= MotionElementBase; }
            static int androidCodeForElementID(idNumber id) { return isMotionElementID(id) ? static_cast<int>(id - MotionElementBase) : static_cast<int>(id); }

            FSAndroidJoystick(int androidDeviceID,
                              idNumber joyStickID,
                              unsigned int numberOfButtons,
                              unsigned int numberOfAnlogSticks,
                              unsigned int numberOfDigitalSticks,
                              bool forceFeedBackSupported ,
                              JavaVM * jvm);
            // Altered (2026-12): builds the device from what Java reported and
            // adds an element for each key and axis.
            FSAndroidJoystick(int androidDeviceID,
                              idNumber joyStickID,
                              const FSAndroidDeviceInfo & info,
                              unsigned int numberOfButtons,
                              unsigned int numberOfAnlogSticks,
                              unsigned int numberOfDigitalSticks);
            unsigned int Init(FSUSBJoystickDeviceManager & usbJoystickManager);
            virtual ~FSAndroidJoystick(){};
            int getAndroidID() const {return _androidDeviceID;}
            virtual FSDeviceType getClassType() const {return FSAndroidJoystickType;}
            virtual const std::string getAPIName() const {return "Android"; }
            // Altered (2026-12): vibration through Android's controller
            // vibrators (FreestickDeviceManager.vibrate). vibrate() is a
            // one-second rumble at full strength.
            virtual unsigned int getVibrationSupport() const;
            virtual bool vibrateMotors(float weakMotor, float strongMotor, unsigned int durationMilliseconds) const;
            virtual void vibrate() const;
            virtual void stopVibrate() const;
            // Altered (2026-12): key codes are buttons and axis codes are
            // axes, hats or triggers, as Android defines them.
            virtual void describeElement(const FSUSBJoyStickInputElement & element,
                                 FSElementCapabilities & capabilities) const;


    };
}

