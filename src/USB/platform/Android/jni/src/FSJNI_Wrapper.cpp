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

#include "USB/platform/Android/jni/src/FSJNI_Wrapper.h"
#include <android/input.h>
#include <algorithm>
#include <climits>
#include <jni.h>
#include <string>
std::vector<IJNICallBack*> JNIBridge::_deviceAddedCallback;
std::vector<IJNICallBack*> JNIBridge::_deviceRemovedCallback;
std::vector<IJNICallBack*> JNIBridge::_deviceUpdateCallback;
JavaVM * JNIBridge::_jvm = nullptr;
jclass JNIBridge::_managerClass = nullptr;
jmethodID JNIBridge::_vibrateMethod = nullptr;

const int  InputDevice_SOURCE_GAMEPAD = 0x00000401;
const int  InputDevice_SOURCE_JOYSTICK = 0x01000010;
const int  InputDevice_SOURCE_DPAD = 0x00000201;

namespace
{
    // Altered (2026-12): callbacks are dispatched by index over the live lists.
    // A listener deregistered during a dispatch is set to null and removed when
    // the outermost dispatch ends, so dispatch never calls a removed listener,
    // never locks and never allocates. All calls are on one thread,
    // normally the Android main thread.
    int dispatchDepth = 0;
    bool needsCompaction = false;

    void addListener(std::vector<IJNICallBack*> & listeners, IJNICallBack * listener)
    {
        if(listener != nullptr && std::find(listeners.begin(), listeners.end(), listener) == listeners.end())
            listeners.push_back(listener);
    }

    void removeListener(std::vector<IJNICallBack*> & listeners, IJNICallBack * listener)
    {
        if(dispatchDepth == 0)
        {
            listeners.erase(std::remove(listeners.begin(), listeners.end(), listener), listeners.end());
            return;
        }
        std::replace(listeners.begin(), listeners.end(), listener, static_cast<IJNICallBack*>(nullptr));
        needsCompaction = true;
    }

    void endDispatch(std::vector<IJNICallBack*> & added, std::vector<IJNICallBack*> & removed, std::vector<IJNICallBack*> & updated)
    {
        if(--dispatchDepth > 0 || !needsCompaction)
            return;
        IJNICallBack * const none = nullptr;
        added.erase(std::remove(added.begin(), added.end(), none), added.end());
        removed.erase(std::remove(removed.begin(), removed.end(), none), removed.end());
        updated.erase(std::remove(updated.begin(), updated.end(), none), updated.end());
        needsCompaction = false;
    }
}


JNIEXPORT void JNICALL Java_org_freestick_FreestickDeviceManager_updateJoystickConnectedStatus(JNIEnv *env, jobject thisObj )
{
	 JavaVM * jvm;
	 env->GetJavaVM(&jvm);
	 JNIBridge::updateJoysticks(jvm);
}

JNIEXPORT jboolean JNICALL Java_org_freestick_FreestickDeviceManager_gamepadDeviceUpdate(JNIEnv *env, jobject thisObj,jint deviceid,jint code,jint type,jfloat value,jint min,jint max)
{
    FS_LOGI("JNI gamepadDeviceUpdate %i %i %f %i,%i",code,type,value,min,max);


    return JNIBridge::updateValue(deviceid, code,static_cast<JNICallBackType> (type), value,min,max,freestick::FSTimestamp()) ? JNI_TRUE : JNI_FALSE;
}

// Altered (2026-12): eventTimeNanos is the input's InputEvent time (CLOCK_MONOTONIC).
JNIEXPORT jboolean JNICALL Java_org_freestick_FreestickDeviceManager_gamepadDeviceUpdateTimed(JNIEnv *env, jobject thisObj,jint deviceid,jint code,jint type,jfloat value,jint min,jint max,jlong eventTimeNanos,jint resolutionNanos)
{
    freestick::FSTimestamp time;
    time.nanoseconds = eventTimeNanos;
    time.resolutionNanoseconds = resolutionNanos > 0 ? static_cast<uint32_t>(resolutionNanos) : 0;
    time.source = freestick::FSTimestampOSEvent;
    time.domain = freestick::FSClockAndroidMonotonic;
    return JNIBridge::updateValue(deviceid, code,static_cast<JNICallBackType> (type), value,min,max,time) ? JNI_TRUE : JNI_FALSE;
}

// Altered (2026-12): FreestickDeviceManager.java reads the controller's name,
// IDs, keys, axis ranges and vibration motors and passes them here;
// axisRanges holds (axis, min, max) triples.
JNIEXPORT void JNICALL Java_org_freestick_FreestickDeviceManager_gamepadWasAddedWithInfo(JNIEnv *env, jobject thisObj,jint HID_ID,jstring name,jint vendorID,jint productID,jintArray keyCodes,jfloatArray axisRanges,jint motorCount)
{
    JNIBridge::setJavaManager(env, thisObj);
    FSAndroidDeviceInfo info;
    info.motorCount = motorCount > 0 ? motorCount : 0;
    if(name != nullptr)
    {
        const char * str = env->GetStringUTFChars(name, NULL);
        if(str != nullptr)
        {
            info.name = str;
            env->ReleaseStringUTFChars(name, str);
        }
    }
    info.vendorID = vendorID;
    info.productID = productID;
    if(keyCodes != nullptr)
    {
        info.keyCodes.resize(static_cast<size_t>(env->GetArrayLength(keyCodes)));
        env->GetIntArrayRegion(keyCodes, 0, static_cast<jsize>(info.keyCodes.size()), info.keyCodes.data());
    }
    if(axisRanges != nullptr)
    {
        std::vector<jfloat> ranges(static_cast<size_t>(env->GetArrayLength(axisRanges)));
        env->GetFloatArrayRegion(axisRanges, 0, static_cast<jsize>(ranges.size()), ranges.data());
        for(size_t i = 0; i + 2 < ranges.size(); i += 3)
            info.axes.push_back(FSAndroidAxisRange{static_cast<int>(ranges[i]), ranges[i + 1], ranges[i + 2]});
    }
    JNIBridge::deviceAdded(HID_ID, info);
}

JNIEXPORT void JNICALL Java_org_freestick_FreestickDeviceManager_gamepadWasAdded(JNIEnv *env, jobject thisObj,jint HID_ID)
{
    //  gamepadWasAdded(devicemanager,HID_ID);
    FS_LOGI("JNI gamePadWasAdded");
    JavaVM * jvm;
    env->GetJavaVM(&jvm);
    JNIBridge::update(HID_ID,UpdateType::addedDevice,jvm);
}

JNIEXPORT void JNICALL Java_org_freestick_FreestickDeviceManager_gamepadWasRemoved(JNIEnv *env, jobject thisObj,jint HID_ID)
{
    //gamepadWasRemoved(devicemanager,HID_ID);
    FS_LOGI("JNI gamePadWasRemoved");

    JNIBridge::update(HID_ID,UpdateType::removedDevice);

}


bool JNIBridge::updateValue(int deviceid,int code,JNICallBackType type,float value,int min,int max,const freestick::FSTimestamp & time)
{
    bool returnValue = false;
    ++dispatchDepth;
    for(size_t i = 0; i < _deviceUpdateCallback.size(); ++i)
    {
        // Altered (2026-12): every listener gets the event; `returnValue ||`
        // used to skip the rest once one had handled it.
        IJNICallBack * listener = _deviceUpdateCallback[i];
        if(listener != nullptr && listener->gamepadWasUpdatedFromJINBridge(deviceid, code, type, value,min,max,time))
            returnValue = true;
    }
    endDispatch(_deviceAddedCallback, _deviceRemovedCallback, _deviceUpdateCallback);
    return returnValue;
}
void JNIBridge::update(int hidDeviceID, UpdateType type)
{
	JNIBridge::update(hidDeviceID,type,NULL);
}

void JNIBridge::update(int hidDeviceID, UpdateType type, JavaVM * jvm)
{
    ++dispatchDepth;
    switch(type)
    { 
    case UpdateType::addedDevice: //  addedDevice = 0
        for(size_t i = 0; i < _deviceAddedCallback.size(); ++i)
        {
            FS_LOGI("Call back from bridge added device");
            if(_deviceAddedCallback[i] != nullptr)
                _deviceAddedCallback[i]->gamepadWasAddedFromJINBridge(hidDeviceID,jvm);
        }
        //run through the _devieAddedCallback map cand call the correct function
        break;
    case UpdateType::removedDevice: // removedDevice = 1
        for(size_t i = 0; i < _deviceRemovedCallback.size(); ++i)
        {
            FS_LOGI("Call back from bridge for device remove");
            if(_deviceRemovedCallback[i] != nullptr)
                _deviceRemovedCallback[i]->gamepadWasRemovedFromJINBridge(hidDeviceID);
        }
        break;

    }
    endDispatch(_deviceAddedCallback, _deviceRemovedCallback, _deviceUpdateCallback);
}

void JNIBridge::deviceAdded(int hidDeviceID, const FSAndroidDeviceInfo & info)
{
    ++dispatchDepth;
    for(size_t i = 0; i < _deviceAddedCallback.size(); ++i)
    {
        if(_deviceAddedCallback[i] != nullptr)
            _deviceAddedCallback[i]->gamepadWasAddedWithInfoFromJINBridge(hidDeviceID,info);
    }
    endDispatch(_deviceAddedCallback, _deviceRemovedCallback, _deviceUpdateCallback);
}

// Altered (2026-12): finds FreestickDeviceManager.vibrate once, for calls
// from native code.
void JNIBridge::setJavaManager(JNIEnv * env, jobject manager)
{
    if(_managerClass != nullptr || env == nullptr || manager == nullptr)
        return;
    JavaVM * jvm = nullptr;
    if(env->GetJavaVM(&jvm) != JNI_OK)
        return;
    jclass managerClass = env->GetObjectClass(manager);
    if(managerClass == nullptr)
        return;
    jmethodID vibrateMethod = env->GetStaticMethodID(managerClass, "vibrate", "(IFFI)Z");
    if(vibrateMethod == nullptr)
    {
        // An older FreestickDeviceManager.java without vibrate.
        env->ExceptionClear();
        FS_LOGW("FreestickDeviceManager.vibrate not found");
    }
    else
    {
        _jvm = jvm;
        _managerClass = static_cast<jclass>(env->NewGlobalRef(managerClass));
        _vibrateMethod = vibrateMethod;
    }
    env->DeleteLocalRef(managerClass);
}

// Altered (2026-12): no allocation; the arguments go to Java on the stack.
bool JNIBridge::vibrate(int hidDeviceID, float weakMotor, float strongMotor, unsigned int durationMilliseconds)
{
    JNIEnv * env = nullptr;
    // Only on a thread Java already knows (normally the main thread).
    if(_managerClass == nullptr || _jvm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK)
        return false;
    jvalue args[4];
    args[0].i = hidDeviceID;
    args[1].f = weakMotor;
    args[2].f = strongMotor;
    args[3].i = static_cast<jint>(std::min(durationMilliseconds, static_cast<unsigned int>(INT_MAX)));
    const jboolean started = env->CallStaticBooleanMethodA(_managerClass, _vibrateMethod, args);
    if(env->ExceptionCheck())
    {
        env->ExceptionClear();
        FS_LOGW("FreestickDeviceManager.vibrate failed for device %i", hidDeviceID);
        return false;
    }
    return started == JNI_TRUE;
}

void JNIBridge::registerDeviceWasAdded(IJNICallBack *listener)
{
    FS_LOGI("Registed for device added");

    addListener(_deviceAddedCallback, listener);
}

void JNIBridge::registerDeviceWasRemoved(IJNICallBack *listener)
{
    FS_LOGI("Registed for device remove");
    addListener(_deviceRemovedCallback, listener);
}

void JNIBridge::registerDeviceWasUpdated(IJNICallBack * listener)
{
    addListener(_deviceUpdateCallback, listener);
}

void JNIBridge::deregisterDeviceWasAdded(IJNICallBack * listener)
{
    removeListener(_deviceAddedCallback, listener);
}

void JNIBridge::deregisterDeviceWasRemoved(IJNICallBack * listener)
{
    removeListener(_deviceRemovedCallback, listener);
}

void JNIBridge::deregisterDeviceWasUpdated(IJNICallBack * listener)
{
    removeListener(_deviceUpdateCallback, listener);
}

void  JNIBridge::updateJoysticks(JavaVM * jvm)
{
    std::vector<jint> currentAttachedJoysticks;
    std::vector<jint> foundJoysticks;
    JNIEnv *env;
    //TODO cache jclass and methodID
#ifdef JDK1_4
    jvm->AttachCurrentThread((void**)(&env),NULL);
#else
    //Old jdk pre 1.4
    jvm->AttachCurrentThread(&env,NULL);
#endif
    jclass inputDeviceClass = env->FindClass("android/view/InputDevice");

    if(!inputDeviceClass)
    {
        FS_LOGI("call from updateJoysticks class not found");
        return ;
    }

    jmethodID getDeviceIDsMethodId = env->GetStaticMethodID(inputDeviceClass,"getDeviceIds","()[I");
    jobject deviceIdsObj = env->CallStaticObjectMethod(inputDeviceClass,getDeviceIDsMethodId);
    jintArray * deviceIdArray = (jintArray *)(&deviceIdsObj);
    int arrayLength = env->GetArrayLength(*deviceIdArray);
    jint* devicesArray = env->GetIntArrayElements(*deviceIdArray, nullptr);


   // FS_LOGI("looking up device getDevice MethodID ");

    jmethodID getDeviceMethodId = env->GetStaticMethodID(inputDeviceClass,"getDevice","(I)Landroid/view/InputDevice;");
    if(!getDeviceMethodId)
    {
        FS_LOGI("get device MethodID lookup failed");
        return;
    }
   // jmethodID toStringMethodID = env->GetMethodID(inputDeviceClass,"toString","()Ljava/lang/String;");


    FS_LOGI("arraylenght %i",arrayLength);
    for(int i = 0;i<arrayLength;i++)
    {
        //FS_LOGI("Found Device in c++ %i index number %i",devicesArray[i],i);

        int currentID = devicesArray[i];
        //FS_LOGI("Calling get Device: %p, %u, %u",env,getDeviceMethodId,currentID);

        jobject currentInputDevice=env->CallStaticObjectMethod(inputDeviceClass,getDeviceMethodId,currentID);

        if(currentInputDevice)
        {
          //  FS_LOGI("found  Device");

            jclass deviceInstanceClass = env->GetObjectClass(currentInputDevice);
            if(!deviceInstanceClass)
            {
                FS_LOGI("deviceInstanceClass not found");
                continue;
            }
          //  FS_LOGI("calling getSources");
            jmethodID deviceSourcesMethodID = env->GetMethodID(deviceInstanceClass,"getSources","()I");

            if(!deviceSourcesMethodID)
            {
                FS_LOGI("device sources MethodID lookup failed");
                continue;
            }
            jmethodID deviceIsVirtualMethodID = env->GetMethodID(deviceInstanceClass,"isVirtual","()Z");

            if(!deviceIsVirtualMethodID)
            {
                FS_LOGI("device isVirtual MethodID lookup failed");
                continue;
            }
         //   FS_LOGI("Looking For Vaild Device");
            int sources = (int) env->CallIntMethod(currentInputDevice,deviceSourcesMethodID);
            if (((sources & InputDevice_SOURCE_GAMEPAD) == InputDevice_SOURCE_GAMEPAD)
                           || ((sources & InputDevice_SOURCE_JOYSTICK)
                           == InputDevice_SOURCE_JOYSTICK) || ((sources & InputDevice_SOURCE_DPAD)
                           == InputDevice_SOURCE_DPAD))
            {
                bool isvirtual = (bool) env->CallBooleanMethod(currentInputDevice,deviceIsVirtualMethodID);
                jmethodID deviceNameMethodID = env->GetMethodID(deviceInstanceClass,"getName","()Ljava/lang/String;");

                if(!deviceNameMethodID)
                {
                        FS_LOGI("device sources getName lookup failed");
                        continue;

                }
                 jstring nameString = (jstring) env->CallObjectMethod(currentInputDevice,deviceNameMethodID);
                 const char * str = env->GetStringUTFChars(nameString, NULL);
                 std::string nameOfJoystick = str;
                 FS_LOGI("Found name of controller %s",str);
                 env->ReleaseStringUTFChars(nameString, str);

                if(!isvirtual && nameOfJoystick.find("HDMI")==std::string::npos && nameOfJoystick.find("amazon-cec")==std::string::npos )
                {
                   FS_LOGI("Vaild Device in c++ %i index number %i",devicesArray[i],i);
                   foundJoysticks.push_back(currentID);
                   std::vector<jint>::iterator itr = std::find(currentAttachedJoysticks.begin(), currentAttachedJoysticks.end(), currentID);
                   if(itr != currentAttachedJoysticks.end())
                   {
                       FS_LOGI("Found in c++ %i in current joysticks",devicesArray[i]);

                       currentAttachedJoysticks.erase(itr);
                   }
                }
            }
            env->DeleteLocalRef(deviceInstanceClass);
            env->DeleteLocalRef(currentInputDevice);
        }
    }
    // Altered (2026-12): report additions once after the scan. This block was
    // inside the per-device loop, so earlier devices were reported again for
    // every later device.
    {
        FS_LOGI("currentAttachedJoysticks size %zu ",currentAttachedJoysticks.size());
        for(std::vector<jint>::iterator itr = currentAttachedJoysticks.begin(); itr != currentAttachedJoysticks.end();++itr)
        {
            JNIBridge::update(*itr,UpdateType::removedDevice,jvm);
        }
        FS_LOGI("foundJoysticks size %zu ",foundJoysticks.size());

        for(std::vector<jint>::iterator itr = foundJoysticks.begin(); itr != foundJoysticks.end();++itr)
        {
            JNIBridge::update(*itr,UpdateType::addedDevice,jvm);
        }
        currentAttachedJoysticks.clear();
        currentAttachedJoysticks = foundJoysticks;


    }
    env->ReleaseIntArrayElements(*deviceIdArray, devicesArray, JNI_ABORT);
    env->DeleteLocalRef(deviceIdsObj);


}
