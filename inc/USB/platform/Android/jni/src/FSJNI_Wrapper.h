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

#include <jni.h>
#include <android/log.h>
#include "common/FSTimestamp.h"
#ifdef FS_LOGGING
#define FS_LOGI(...) ((void)__android_log_print(ANDROID_LOG_INFO, "native-activity", __VA_ARGS__))
#define FS_LOGW(...) ((void)__android_log_print(ANDROID_LOG_WARN, "native-activity", __VA_ARGS__))
#else
#define FS_LOGI(...)
#define FS_LOGW(...)
#endif
typedef enum
{
    JoystickAdded = 0,
    JoystickRemoved =1,
    KeyEvent = 2,
    MotionEvent = 3
}JNICallBackType;

enum class UpdateType:int
{
   addedDevice = 0,
   removedDevice = 1
};

#ifdef __cplusplus
#include <string>
#include <vector>

// Altered (2026-12): what FreestickDeviceManager.java reports about a controller.
struct FSAndroidAxisRange
{
    int axis;
    float min;
    float max;
};
struct FSAndroidDeviceInfo
{
    std::string name;
    int vendorID = 0;
    int productID = 0;
    std::vector<int> keyCodes;               // gamepad and D-pad keys the device has
    std::vector<FSAndroidAxisRange> axes;    // joystick axes with their ranges
    int motorCount = 0;                      // vibration motors
};

extern "C" {
#endif
    JNIEXPORT void JNICALL Java_org_freestick_FreestickDeviceManager_gamepadWasAdded(JNIEnv *env, jobject thisObj,jint HID_ID);
    // Altered (2026-12): adds a controller with the information Java read from InputDevice.
    JNIEXPORT void JNICALL Java_org_freestick_FreestickDeviceManager_gamepadWasAddedWithInfo(JNIEnv *env, jobject thisObj,jint HID_ID,jstring name,jint vendorID,jint productID,jintArray keyCodes,jfloatArray axisRanges,jint motorCount);
    JNIEXPORT void JNICALL Java_org_freestick_FreestickDeviceManager_gamepadWasRemoved(JNIEnv *env, jobject thisObj,jint HID_ID);
    // Altered (2026-12): returns jboolean to match the Java declaration.
    JNIEXPORT jboolean JNICALL Java_org_freestick_FreestickDeviceManager_gamepadDeviceUpdate(JNIEnv *env, jobject thisObj,jint deviceid,jint code,jint type,jfloat value,jint min,jint max);
    // Altered (2026-12): the same, with when Android received the input.
    JNIEXPORT jboolean JNICALL Java_org_freestick_FreestickDeviceManager_gamepadDeviceUpdateTimed(JNIEnv *env, jobject thisObj,jint deviceid,jint code,jint type,jfloat value,jint min,jint max,jlong eventTimeNanos,jint resolutionNanos);
    JNIEXPORT void JNICALL Java_org_freestick_FreestickDeviceManager_updateJoystickConnectedStatus(JNIEnv *env, jobject thisObj );
#ifdef __cplusplus
}
class IJNICallBack
{
public:
    virtual void gamepadWasAddedFromJINBridge(int hid_id,JavaVM * jvm) = 0;
    virtual void gamepadWasAddedWithInfoFromJINBridge(int hid_id,const FSAndroidDeviceInfo & info) = 0;
    virtual void gamepadWasRemovedFromJINBridge(int hid_id) = 0;
    // Altered (2026-12): time is when Android received the input (unavailable when not known).
    virtual bool gamepadWasUpdatedFromJINBridge(int deviceid,int code,JNICallBackType type,float value,int min,int max,const freestick::FSTimestamp & time) = 0;
};

// Altered (2026-12): the deregister methods were empty, so a destroyed manager
// kept receiving callbacks; they now remove the listener, and
// deregisterDeviceWasUpdated was added. Registering twice is ignored.
// All calls happen on one thread, normally the Android main thread (no locking).
class JNIBridge
{
    public:
        //TODO use flag to make this all the register call backs two functions
       static void registerDeviceWasAdded(IJNICallBack * listener);
       static void registerDeviceWasRemoved(IJNICallBack * listener);
       static void registerDeviceWasUpdated(IJNICallBack * listener);
       static void deregisterDeviceWasAdded(IJNICallBack * listener);
       static void deregisterDeviceWasRemoved(IJNICallBack * listener);
       static void deregisterDeviceWasUpdated(IJNICallBack * listener);
       static void deviceAdded(int hidDeviceID, const FSAndroidDeviceInfo & info);
       static void update(int hidDeviceID, UpdateType type);
       static void update(int hidDeviceID, UpdateType type,JavaVM * jvm);
       static bool updateValue(int deviceid,int code,JNICallBackType type,float value,int min,int max,const freestick::FSTimestamp & time);
       static void updateJoysticks(JavaVM * jvm);
       // Altered (2026-12): FreestickDeviceManager.vibrate. Strengths 0 to 1;
       // 0 milliseconds stops. Returns false when Java could not (or before a
       // controller was added, which is when the Java class is found).
       static bool vibrate(int hidDeviceID, float weakMotor, float strongMotor, unsigned int durationMilliseconds);
       static void setJavaManager(JNIEnv * env, jobject manager);
    private:
        static JavaVM * _jvm;
        static jclass _managerClass;
        static jmethodID _vibrateMethod;
        static std::vector<IJNICallBack*> _deviceAddedCallback;
        static std::vector<IJNICallBack*> _deviceRemovedCallback;
        static std::vector<IJNICallBack*> _deviceUpdateCallback;
};
#endif
