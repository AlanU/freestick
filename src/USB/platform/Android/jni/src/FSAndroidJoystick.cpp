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

#include "USB/platform/Android/jni/src/FSAndroidJoystick.h"
#include <android/log.h>
#include <android/input.h>
#ifdef FS_LOGGING
#define FS_LOGI(...) ((void)__android_log_print(ANDROID_LOG_INFO, "freestick", __VA_ARGS__))
#define FS_LOGW(...) ((void)__android_log_print(ANDROID_LOG_WARN, "freestick", __VA_ARGS__))
#else
#define FS_LOGI(...)
#define FS_LOGW(...)
#endif
#include <jni.h>
#include <algorithm>
#include <cmath>
using namespace freestick;

FSAndroidJoystick::FSAndroidJoystick(int androidDeviceID,
                                    idNumber joyStickID,
                                    const FSAndroidDeviceInfo & info,
                                    unsigned int numberOfButtons,
                                    unsigned int numberOfAnlogSticks,
                                    unsigned int numberOfDigitalSticks):FSUSBJoystick(joyStickID,
                                                                                numberOfButtons,
                                                                                numberOfAnlogSticks,
                                                                                numberOfDigitalSticks,
                                                                                info.motorCount > 0,
                                                                                static_cast<vendorIDType>(info.vendorID),
                                                                                static_cast<productIDType>(info.productID))
{
    _androidDeviceID = androidDeviceID;
    _motorCount = info.motorCount > 0 ? static_cast<unsigned int>(info.motorCount) : 0;
    _productIDFriendlyName = info.name;
    _friendlyName = info.name;
    for(int keyCode : info.keyCodes)
        addElement(keyElementID(keyCode), 0, 1);
    for(const FSAndroidAxisRange & range : info.axes)
        addElement(motionElementID(range.axis), static_cast<minMaxNumber>(std::lround(range.min)), static_cast<minMaxNumber>(std::lround(range.max)));
}

void FSAndroidJoystick::describeElement(const FSUSBJoyStickInputElement & element,
                                        FSElementCapabilities & capabilities) const
{
    describeElementValues(element, capabilities, FSInfoPlatform);
    capabilities.kindSource = FSInfoPlatform;
    if(!isMotionElementID(element.getJoystickID()))
    {
        capabilities.kind = FSElementButton;
        return;
    }
    switch(androidCodeForElementID(element.getJoystickID()))
    {
    case AMOTION_EVENT_AXIS_HAT_X:
    case AMOTION_EVENT_AXIS_HAT_Y:
        capabilities.kind = FSElementHat;
        break;
    case AMOTION_EVENT_AXIS_LTRIGGER:
    case AMOTION_EVENT_AXIS_RTRIGGER:
    case AMOTION_EVENT_AXIS_GAS:
    case AMOTION_EVENT_AXIS_BRAKE:
        capabilities.kind = FSElementTrigger;
        break;
    default:
        capabilities.kind = FSElementAxis;
        break;
    }
}

void FSAndroidJoystick::addElement(idNumber id, minMaxNumber min, minMaxNumber max)
{
    FSUSBJoyStickInputElement newElement(id, getJoystickID(), min, max, _vendorID, _productID, nullptr, 0, ++_elementCount);
    addInputElement(newElement);
}

FSAndroidJoystick::FSAndroidJoystick(int androidDeviceID,
                                    idNumber joyStickID,
                                    unsigned int numberOfButtons,
                                    unsigned int numberOfAnlogSticks,
                                    unsigned int numberOfDigitalSticks,
                                    bool forceFeedBackSupported,JavaVM * jvm ):FSUSBJoystick(joyStickID,
                                                                                numberOfButtons,
                                                                                numberOfAnlogSticks,
                                                                                numberOfDigitalSticks,
                                                                                forceFeedBackSupported,
                                                                                -1,
                                                                                -1 )

{

    _androidDeviceID = androidDeviceID;
    JNIEnv *env;
    //TODO cache jclass and methodID
#ifdef JDK1_4
    jvm->AttachCurrentThread((void**)(&env),NULL);
#else
    //Old jdk pre 1.4
    jvm->AttachCurrentThread(&env,NULL);
#endif
    jclass inputDeviceClass = env->FindClass("android/view/InputDevice");
    bool error = false;
    if(!inputDeviceClass)
    {
        FS_LOGI("call from updateJoysticks class not found");
        error = true;
    }

    jmethodID getDeviceMethodId = env->GetStaticMethodID(inputDeviceClass,"getDevice","(I)Landroid/view/InputDevice;");
    if(!getDeviceMethodId)
    {
        FS_LOGI("get device MethodID lookup failed");
        error = true;
    }
    jobject currentInputDevice=env->CallStaticObjectMethod(inputDeviceClass,getDeviceMethodId,androidDeviceID);

    if(currentInputDevice)
    {
        jclass deviceInstanceClass = env->GetObjectClass(currentInputDevice);
        if(!deviceInstanceClass)
        {
            FS_LOGI("deviceInstanceClass not found");
            error = true;
        }

        jmethodID deviceNameMethodID = env->GetMethodID(deviceInstanceClass,"getName","()Ljava/lang/String;");

        if(!deviceNameMethodID)
        {
                FS_LOGI("device sources getName lookup failed");
                error = true;

        }
         jstring nameString = (jstring) env->CallObjectMethod(currentInputDevice,deviceNameMethodID);
         const char * str = env->GetStringUTFChars(nameString, NULL);
         _productIDFriendlyName = str;
         _friendlyName = str;
         FS_LOGI("Found name of controller %s",str);
         env->ReleaseStringUTFChars(nameString, str);

         /*Requires sdk 19 or greater
          * try
         {
            jmethodID deviceVendorIdMethodID = env->GetMethodID(deviceInstanceClass,"getVendorId","()I");

            if(!deviceVendorIdMethodID)
            {
                    FS_LOGI("device vendor id lookup failed");
                    error = true;

            }
            else
            {
                _vendorID = (long) env->CallIntMethod(currentInputDevice,deviceVendorIdMethodID);
            }
        }
        catch(int e){}
        try
        {
            jmethodID deviceProductIdMethodID = env->GetMethodID(deviceInstanceClass,"getProductId ","()I");

            if(!deviceProductIdMethodID)
            {
                    FS_LOGI("device product ID lookup failed");
                    error = true;

            }
            else
            {
                _productID = (long) env->CallIntMethod(currentInputDevice,deviceProductIdMethodID);
            }
        }
        catch(int e){}*/


         env->DeleteLocalRef(deviceInstanceClass);
         env->DeleteLocalRef(currentInputDevice);
    }


}

unsigned int FSAndroidJoystick::Init(FSUSBJoystickDeviceManager & usbJoystickManager)
{
    return 0;
}

unsigned int FSAndroidJoystick::getVibrationSupport() const
{
    if(_motorCount == 0)
        return FSVibrationNone;
    return FSVibrationStrength | FSVibrationDuration | FSVibrationStop |
           (_motorCount > 1 ? FSVibrationSeparateMotors : FSVibrationNone);
}

bool FSAndroidJoystick::vibrateMotors(float weakMotor, float strongMotor, unsigned int durationMilliseconds) const
{
    if(_motorCount == 0 || durationMilliseconds == 0)
        return false;
    // NaN and negative values are off.
    const float weak = weakMotor > 0 ? std::min(weakMotor, 1.0f) : 0.0f;
    const float strong = strongMotor > 0 ? std::min(strongMotor, 1.0f) : 0.0f;
    return JNIBridge::vibrate(_androidDeviceID, weak, strong, durationMilliseconds);
}

void FSAndroidJoystick::vibrate() const
{
    vibrateMotors(1.0f, 1.0f, 1000);
}

void FSAndroidJoystick::stopVibrate() const
{
    if(_motorCount > 0)
        JNIBridge::vibrate(_androidDeviceID, 0.0f, 0.0f, 0);
}

