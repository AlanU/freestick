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

#include "USB/platform/Android/jni/src/FSHIDAndroidJoysickDeviceManager.h"
#include "USB/platform/NULL/FSUSBNullDevice.h"
#include "USB/platform/Android/jni/src/FSJNI_Wrapper.h"
#include <android/log.h>
#include <android/input.h>
#include <android/keycodes.h>
#include "USB/platform/Android/jni/src/FSAndroidJoystick.h"
using namespace freestick;
#define ANDROID_AXIS_X 0
#define ANDROID_AXIS_Y 1
#define ANDROID_AXIS_Z 11
#define ANDROID_AXIS_RZ 14
//standard for right trigger on android
#define ANDROID_AXIS_RTRIGGER 18
#define ANDROID_AXIS_THROTTLE 19
#define ANDROID_AXIS_GAS 22
//standard for left trigger on android
#define ANDROID_AXIS_LTRIGGER 17
#define ANDROID_AXIS_BRAKE 23
//dpad when reporing as a hat stick
#define ANDROID_AXIS_HAT_X 15
#define ANDROID_AXIS_HAT_Y 16

void FSHIDAndroidJoysickDeviceManager::addAndroidMapping(unsigned int androidEventType,FSDeviceInput deviceInput)
{
    if(FS_isAxis(deviceInput) || FS_isTrigger(deviceInput))
    {
        _androidAxisnUsageMapToInputEvent[androidEventType] = deviceInput;
    }
    else
    {
        _androidButtonUsageMapToInputEvent[androidEventType] = deviceInput;
    }
}

// Altered (2026-12): stop JNI callbacks from reaching this manager once it is
// destroyed. Previously JNIBridge kept the raw pointer forever, so input after
// the host recreated the manager or called init twice could reach a deleted
// manager.
FSHIDAndroidJoysickDeviceManager::~FSHIDAndroidJoysickDeviceManager()
{
    JNIBridge::deregisterDeviceWasAdded(this);
    JNIBridge::deregisterDeviceWasRemoved(this);
    JNIBridge::deregisterDeviceWasUpdated(this);
}


FSHIDAndroidJoysickDeviceManager::FSHIDAndroidJoysickDeviceManager()
{

    _androidButtonUsageMapToInputEvent[AKEYCODE_DPAD_UP] = DPadUp;
    _androidButtonUsageMapToInputEvent[AKEYCODE_DPAD_DOWN] = DPadDown;
    _androidButtonUsageMapToInputEvent[AKEYCODE_DPAD_LEFT] = DPadLeft;
    _androidButtonUsageMapToInputEvent[AKEYCODE_DPAD_RIGHT] = DPadRight;
    _androidButtonUsageMapToInputEvent[AKEYCODE_DPAD_RIGHT] = DPadRight;
    _androidButtonUsageMapToInputEvent[AKEYCODE_DPAD_CENTER] = ButtonA;
    _androidButtonUsageMapToInputEvent[AKEYCODE_BUTTON_X] = ButtonX;
    _androidButtonUsageMapToInputEvent[AKEYCODE_BUTTON_Y] = ButtonY;
    _androidButtonUsageMapToInputEvent[AKEYCODE_BUTTON_A] = ButtonA;
    _androidButtonUsageMapToInputEvent[AKEYCODE_BUTTON_B] = ButtonB;
    _androidButtonUsageMapToInputEvent[AKEYCODE_BUTTON_L1] = LeftShoulder;
    _androidButtonUsageMapToInputEvent[AKEYCODE_BUTTON_R1] = RightShoulder;
    _androidButtonUsageMapToInputEvent[AKEYCODE_BUTTON_L2] = LeftShoulder2;
    _androidButtonUsageMapToInputEvent[AKEYCODE_BUTTON_R2] = RightShoulder2;
    _androidButtonUsageMapToInputEvent[AKEYCODE_BUTTON_SELECT] = ButtonSelect;
    _androidButtonUsageMapToInputEvent[AKEYCODE_BUTTON_START] = ButtonStart;
    _androidButtonUsageMapToInputEvent[AKEYCODE_MENU] = ButtonStart;
    _androidButtonUsageMapToInputEvent[AKEYCODE_BUTTON_THUMBL] = Axis1Button;
    _androidButtonUsageMapToInputEvent[AKEYCODE_BUTTON_THUMBR] = Axis2Button;

    _androidAxisnUsageMapToInputEvent[ANDROID_AXIS_X] = XAxis;
    _androidAxisnUsageMapToInputEvent[ANDROID_AXIS_Y] = YAxis;

    _androidAxisnUsageMapToInputEvent[ANDROID_AXIS_Z] = XAxis2;
    _androidAxisnUsageMapToInputEvent[ANDROID_AXIS_RZ] = YAxis2;

    _androidAxisnUsageMapToInputEvent[ANDROID_AXIS_LTRIGGER] = Trigger1;
    _androidAxisnUsageMapToInputEvent[ANDROID_AXIS_BRAKE] = Trigger1;

    _androidAxisnUsageMapToInputEvent[ANDROID_AXIS_RTRIGGER] = Trigger2;
    _androidAxisnUsageMapToInputEvent[ANDROID_AXIS_THROTTLE] = Trigger2;
    _androidAxisnUsageMapToInputEvent[ANDROID_AXIS_GAS] = Trigger2;


}


void FSHIDAndroidJoysickDeviceManager::init(JavaVM * jvm)
{
    _jvm = jvm;
    init();
    JNIBridge::updateJoysticks(_jvm);
}


void FSHIDAndroidJoysickDeviceManager::init( )
{
    if(!_initialized)
    {
        FSUSBDeviceManager::init();
        _initialized = true;
    }

    JNIBridge::registerDeviceWasAdded(this);
    JNIBridge::registerDeviceWasRemoved(this);
    JNIBridge::registerDeviceWasUpdated(this);
}

// Altered (2026-12):
// - Key events: Java passes the KeyEvent action (ACTION_DOWN = 0, ACTION_UP = 1)
//   as the value. That value was forwarded unchanged, so a pressed button
//   reported -1 and a released one +1. It now reports 1 when pressed and 0
//   when released, in the 0..1 range, like other FreeStick buttons.
// - Events carry the element ID of the key or axis (see FSAndroidJoystick), so
//   they match the device's element table.
// - Hat (D-pad) state is per device and tracks the held direction; see updateHat.
bool FSHIDAndroidJoysickDeviceManager::gamepadWasUpdatedFromJINBridge(int deviceid,int code,JNICallBackType type,float value,minMaxNumber min,minMaxNumber max,const FSTimestamp & time)
{
    FS_LOGI("From C++ GamePad was updated with type %u",type);
    // Every input from Java sets its own time, so no earlier time is left over.
    setSourceTimestamp(time);

    std::map<int,elementID>::const_iterator device = _androidIDToIDMap.find(deviceid);
    if(device == _androidIDToIDMap.end())
    {
        FS_LOGI("Could not find device %i",deviceid);
        return false;
    }
    const idNumber joystickID = device->second;

    if(type == MotionEvent && (code == ANDROID_AXIS_HAT_X || code == ANDROID_AXIS_HAT_Y))
    {
        return updateHat(deviceid,code,value,min,max);
    }

    std::map<unsigned int,FSDeviceInput > & usageMap = (type == MotionEvent) ? _androidAxisnUsageMapToInputEvent : _androidButtonUsageMapToInputEvent;
    std::map<unsigned int,FSDeviceInput >::const_iterator mapping = usageMap.find(code);
    if(mapping == usageMap.end() || mapping->second == Unknown)
    {
        FS_LOGI("Unknown input type for %i ",code);
        return false;
    }
    const FSDeviceInput inputType = mapping->second;
    FS_LOGI("device %i with code %i min %i max %i with value %f",deviceid,code,min,max,value);

    if(type == KeyEvent)
    {
        const bool pressed = (value == 0);   // KeyEvent.ACTION_DOWN
        inputOnDeviceChanged(FS_BUTTON_EVENT,
                             pressed ? FSInputPressed : FSInputRest,
                             inputType,
                             joystickID,
                             FSAndroidJoystick::keyElementID(code),
                             pressed ? 1 : 0,
                             0,
                             0,
                             1);
        return true;
    }

    FreeStickEventType eventType = FS_AXIS_EVENT;
    if (inputType == Trigger1 || inputType == Trigger2)
    {
        eventType = FS_TRIGGER_EVENT;

        //float newNormilzedValue = (value/(float)min);
        value = (value) * 2.0f-1.0f;
    }
    FS_LOGI("inputOnDeviceChangedWithNormilzedValues %f ",value);
    inputOnDeviceChangedWithNormilzedValues(eventType,FSInputChanged,inputType,joystickID,FSAndroidJoystick::motionElementID(code),value,0);
    return true;
}

// Altered (2026-12): the D-pad as a hat axis. Each axis holds at most one
// direction per device. A new direction first releases the held one (left to
// right without passing through 0 used to leave left pressed), and a repeated
// value is ignored (every stick movement re-sends the hat value, which used to
// push the same direction again). Releasing reports 0 and pressing 1, in the
// 0..1 range used for D-pad keys.
bool FSHIDAndroidJoysickDeviceManager::updateHat(int deviceid,int code,float value,minMaxNumber min,minMaxNumber max)
{
    const idNumber joystickID = _androidIDToIDMap[deviceid];
    const idNumber elementID = FSAndroidJoystick::motionElementID(code);
    HatState & state = _hatState[deviceid];
    FSDeviceInput & held = (code == ANDROID_AXIS_HAT_X) ? state.x : state.y;
    FSDeviceInput direction = Unknown;
    if(value > 0.5f)
        direction = (code == ANDROID_AXIS_HAT_X) ? DPadRight : DPadDown;
    else if(value < -0.5f)
        direction = (code == ANDROID_AXIS_HAT_X) ? DPadLeft : DPadUp;

    if(direction == held)
        return true;
    if(held != Unknown)
    {
        const FSDeviceInput released = held;
        held = Unknown;
        inputOnDeviceChanged(FS_BUTTON_EVENT,FSInputRest,released,joystickID,elementID,0,1,0,1);
    }
    if(direction != Unknown)
    {
        held = direction;
        inputOnDeviceChanged(FS_BUTTON_EVENT,FSInputPressed,direction,joystickID,elementID,1,0,0,1);
    }
    return true;
}

// Altered (2026-12): the FreeStick input an Android element maps to. Hat
// elements map to the negative direction for negative values and to the
// positive direction otherwise.
FSDeviceInput FSHIDAndroidJoysickDeviceManager::inputForElement(idNumber elementID, float value) const
{
    const int code = FSAndroidJoystick::androidCodeForElementID(elementID);
    if(FSAndroidJoystick::isMotionElementID(elementID))
    {
        if(code == ANDROID_AXIS_HAT_X)
            return value < 0 ? DPadLeft : DPadRight;
        if(code == ANDROID_AXIS_HAT_Y)
            return value < 0 ? DPadUp : DPadDown;
        std::map<unsigned int,FSDeviceInput >::const_iterator mapping = _androidAxisnUsageMapToInputEvent.find(code);
        return mapping == _androidAxisnUsageMapToInputEvent.end() ? Unknown : mapping->second;
    }
    std::map<unsigned int,FSDeviceInput >::const_iterator mapping = _androidButtonUsageMapToInputEvent.find(code);
    return mapping == _androidButtonUsageMapToInputEvent.end() ? Unknown : mapping->second;
}

bool FSHIDAndroidJoysickDeviceManager::doesDeviceHaveDeviceInput(idNumber deviceID,FSDeviceInput inputToLookFor)
{
    const FSBaseDevice * device = getDevice(deviceID);
    if(device == NULL || device->getClassType() != FSAndroidJoystickType)
        return FSUSBJoystickDeviceManager::doesDeviceHaveDeviceInput(deviceID,inputToLookFor);
    const FSAndroidJoystick * joystick = static_cast<const FSAndroidJoystick *>(device);
    for(idNumber elementID : joystick->getElementIds())
    {
        if(inputForElement(elementID, -1) == inputToLookFor || inputForElement(elementID, 1) == inputToLookFor)
            return true;
    }
    return false;
}

FSUSBElementInfoMap FSHIDAndroidJoysickDeviceManager::lookUpDeviceInputFromID(idNumber deviceID, idNumber controlID, minMaxNumber min, minMaxNumber max,physicalValueNumber value)
{
    const FSBaseDevice * device = getDevice(deviceID);
    if(device == NULL || device->getClassType() != FSAndroidJoystickType)
        return FSUSBJoystickDeviceManager::lookUpDeviceInputFromID(deviceID,controlID,min,max,value);
    return FSUSBElementInfoMap(min,max,inputForElement(controlID,static_cast<float>(value)),FSInputChanged);
}


void FSHIDAndroidJoysickDeviceManager::gamepadWasAddedFromJINBridge(int deviceID,JavaVM * jvm)
{
    FS_LOGI("From C++ GamePad was added ");
    if(_androidIDToIDMap.find(deviceID) == _androidIDToIDMap.end())
    {
        elementID newdeviceID = this->getNextID();
        _androidIDToIDMap[deviceID] = newdeviceID;
       this->addDevice(new FSAndroidJoystick(deviceID,newdeviceID,0,0,0,false,jvm));
    }
}

// Altered (2026-12): adds a controller from what FreestickDeviceManager.java
// read from InputDevice: IDs, name, keys and axis ranges become the device's
// counts and element table. (The path above leaves IDs at -1, counts at 0 and
// the element table empty.)
void FSHIDAndroidJoysickDeviceManager::gamepadWasAddedWithInfoFromJINBridge(int deviceID,const FSAndroidDeviceInfo & info)
{
    FS_LOGI("From C++ GamePad was added with info");
    if(_androidIDToIDMap.find(deviceID) != _androidIDToIDMap.end())
        return;

    unsigned int buttons = 0;
    bool hasDigitalStick = false;
    for(int keyCode : info.keyCodes)
    {
        const FSDeviceInput input = inputForElement(FSAndroidJoystick::keyElementID(keyCode), 0);
        if(input == DPadUp || input == DPadDown || input == DPadLeft || input == DPadRight)
            hasDigitalStick = true;
        else
            ++buttons;
    }
    bool x = false, y = false, z = false, rz = false;
    for(const FSAndroidAxisRange & range : info.axes)
    {
        x = x || range.axis == ANDROID_AXIS_X;
        y = y || range.axis == ANDROID_AXIS_Y;
        z = z || range.axis == ANDROID_AXIS_Z;
        rz = rz || range.axis == ANDROID_AXIS_RZ;
        hasDigitalStick = hasDigitalStick || range.axis == ANDROID_AXIS_HAT_X || range.axis == ANDROID_AXIS_HAT_Y;
    }
    const unsigned int analogSticks = (x && y ? 1 : 0) + (z && rz ? 1 : 0);

    elementID newdeviceID = this->getNextID();
    _androidIDToIDMap[deviceID] = newdeviceID;
    _hatState.erase(deviceID);
    this->addDevice(new FSAndroidJoystick(deviceID,newdeviceID,info,buttons,analogSticks,hasDigitalStick ? 1 : 0));
}

void FSHIDAndroidJoysickDeviceManager::gamepadWasRemovedFromJINBridge(int deviceID)
{
      FS_LOGI("From C++ GamePad trying to remove %i",deviceID);
     FSBaseDevice * device = NULL;
    if(_androidIDToIDMap.find(deviceID) != _androidIDToIDMap.end())
    {
        FS_LOGI("From C++ GamePad was found and is going to be removed ");
        device = (FSBaseDevice *)this->getDevice(_androidIDToIDMap[deviceID]);
        _androidIDToIDMap.erase(deviceID);
        _hatState.erase(deviceID);
        if(device != NULL)
        {
            FS_LOGI("From C++ GamePad is going to be removed ");
            this->removeDevice(device);
        }
    }

}

void FSHIDAndroidJoysickDeviceManager::update()
{
    //JNIBridge::updateJoysticks(_jvm);
}
