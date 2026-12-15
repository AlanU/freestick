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
#include "USB/common/FSUSBJoystickDeviceManager.h"
#include "FSJNI_Wrapper.h"
#include "common/FSTypes.h"
#include <jni.h>
#include <map>
namespace freestick
{
    class FSHIDAndroidJoysickDeviceManager : public FSUSBJoystickDeviceManager , IJNICallBack
    {
    public:
        FSHIDAndroidJoysickDeviceManager();
        ~FSHIDAndroidJoysickDeviceManager() override;
        void init(JavaVM * jvm);
        void init() override;
        void gamepadWasAddedFromJINBridge(int hid_id,JavaVM * jvm) override;
        void gamepadWasAddedWithInfoFromJINBridge(int hid_id,const FSAndroidDeviceInfo & info) override;
        void gamepadWasRemovedFromJINBridge(int hid_id) override;
        bool gamepadWasUpdatedFromJINBridge(int deviceid,int code,JNICallBackType type,float value,minMaxNumber min,minMaxNumber max,const FSTimestamp & time) override;
        void addAndroidMapping(unsigned int androidEventType,FSDeviceInput deviceInput);
        void update();
        // Altered (2026-12): answer from the Android key/axis maps and the
        // device's reported keys and axes instead of the USB vendor/product
        // maps, which never contain Android devices.
        bool doesDeviceHaveDeviceInput(idNumber deviceID,FSDeviceInput inputToLookFor) override;
        FSUSBElementInfoMap lookUpDeviceInputFromID(idNumber deviceID, idNumber controlID, minMaxNumber min, minMaxNumber max,physicalValueNumber value) override;
    private:
        // Altered (2026-12): the D-pad direction currently held on each hat
        // axis, per Android device. Previously two static stacks were shared
        // by every device and every manager.
        struct HatState
        {
            FSDeviceInput x = Unknown;
            FSDeviceInput y = Unknown;
        };
        std::map<int,HatState> _hatState;
        bool updateHat(int deviceid,int code,float value,minMaxNumber min,minMaxNumber max);
        FSDeviceInput inputForElement(idNumber elementID, float value) const;

        std::map<int,elementID> _androidIDToIDMap;
        //Requires two maps since motion events and key events defines collide
        std::map<unsigned int,FSDeviceInput > _androidButtonUsageMapToInputEvent;//KeyEvents
        std::map<unsigned int,FSDeviceInput > _androidAxisnUsageMapToInputEvent;//MotionEvents

        JNIEnv *_jniEvn = nullptr;
        JavaVM * _jvm = nullptr;
        // Altered (2026-12): init runs the base initialization once. A second
        // base init cleared the device table while the Android ID map still
        // held those devices, so they could never be added again.
        bool _initialized = false;


    };
}
