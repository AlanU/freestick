/**************************************************************************
Created by Alan Uthoff on 11/12/2013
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

#include "USB/common/FSUSBJoyStickInputElement.h"
#include "USB/common/FSUSBJoystick.h"
#include "USB/common/FSUSBJoystickDeviceManager.h"
#include <time.h>
#include <cstdlib>

using namespace freestick;
FSUSBJoyStickInputElement::FSUSBJoyStickInputElement():FSUSBDevice()
{
      firstTime = time(nullptr);
}

void FSUSBJoyStickInputElement::EmptyQue(std::stack<FSUSBElementInfoMap> & infoMapsToReturn,unsigned int sizeToleft)
{

    while(_lastValueStack.size() >sizeToleft)
    {
      minMaxNumber stackValue = _lastValueStack.front();
      FSUSBElementInfoMap LastValueMap =  _usbDeviceManager->lookUpDeviceInputFromUSBID(_vendorID,_productID,getJoystickID(),_elementMin,_elementMax,stackValue);
      FSUSBElementInfoMap map = FSUSBElementInfoMap(LastValueMap.getMin(),LastValueMap.getMax(),LastValueMap.getDeviceInput(),FSInputRest);
      infoMapsToReturn.push(map);
      _lastValueStack.pop();
    }
}


//TODO change inputValue to a long for windows
void FSUSBJoyStickInputElement::getMapping(int inputValue ,std::stack<FSUSBElementInfoMap> & infoMapsToReturn)
{

    //asset(_usbDeviceManager != NULL);
   FSUSBElementInfoMap map = _usbDeviceManager->lookUpDeviceInputFromUSBID(_vendorID,_productID,getJoystickID(),_elementMin,_elementMax,inputValue);
   if(map.getDeviceInput() == LastValueUp)
   {
       EmptyQue(infoMapsToReturn,0);
   }
   else
   {

       if (_useLastValueStack && _lastValueStack.size() >2)
       {
            EmptyQue(infoMapsToReturn,(unsigned int)_lastValueStack.size()-1);
       }


      infoMapsToReturn.push(map);


   }
    this->setValue(inputValue);

}

bool FSUSBJoyStickInputElement::isValueInDeadZone(minMaxNumber value)
{
    if(_calibrated && _needsDeadZone)
    {
        if (value <= _deadZoneMax && value >= _deadZoneMin)
        {
            return false;
        }
    }
    else if(_needsDeadZone && !_calibrated )
    {
        return false;
    }
    return true;
}

void FSUSBJoyStickInputElement::setValue(minMaxNumber newValue)
{
    double diffranceInTime = difftime(time(NULL),firstTime);

    // Learn only the jitter around the resting value. A value further away is a
    // stick the player already moved: learning it would leave the stick dead.
    if(_needsDeadZone && !_calibrated  && (diffranceInTime <1.5) &&
       newValue >= _deadZoneLimitMin && newValue <= _deadZoneLimitMax)
    {
   
        if(_deadZoneMax < newValue)
        {
            _deadZoneMax = newValue;
        }
        if(_deadZoneMin > newValue)
        {
            _deadZoneMin = newValue;
        }
        
    }

    if( diffranceInTime>0.3 && (!_calibrated && _needsDeadZone))
    {
        
        _calibrated = true;

    }
   
    if (_intialized == false)
    {
        _oldValue = newValue;
        _value = newValue;
        _intialized = true;
    }
    if (newValue != _value )
    {
        _oldValue = _value;
        _value = newValue;

    }
    if(_useLastValueStack ) {_lastValueStack.push(_value);}
}

void FSUSBJoyStickInputElement::updateUsesLastValueStack()
{
    _useLastValueStack = _usbDeviceManager != NULL &&
            _usbDeviceManager->doesElementHaveDeviceInputForValue(_vendorID,_productID,getJoystickID(),LastValueUp);
    if(!_useLastValueStack)
    {
        while(!_lastValueStack.empty())
        {
            _lastValueStack.pop();
        }
    }
}

FSUSBJoyStickInputElement::FSUSBJoyStickInputElement(idNumber id,  idNumber parentID, minMaxNumber elementMin, minMaxNumber elementMax ,vendorIDType vendorID,productIDType productID,FSUSBDeviceManager & _manager,physicalValueNumber currentValue,minMaxNumber buttonNumber):FSUSBDevice(id,vendorID,productID)
{
    _buttonNumber = buttonNumber;
     _elementMin = elementMin;
     _elementMax = elementMax;
     _oldValue = -1;
    _value = -2;
    _intialized =false;
    _usbDeviceManager = &_manager;

    _needsDeadZone = false;
    _calibrated =false;

    _useLastValueStack = false;

    _parentID = parentID;

    _useLastValueStack = _usbDeviceManager->doesElementHaveDeviceInputForValue(vendorID,productID,id,LastValueUp);

    calibrate(currentValue,elementMin,elementMax);

    firstTime = time(nullptr);

}

FSUSBJoyStickInputElement::FSUSBJoyStickInputElement(idNumber id,  idNumber parentID, minMaxNumber elementMin, minMaxNumber elementMax ,vendorIDType vendorID,productIDType productID,FSUSBDeviceManager * _manager,physicalValueNumber currentValue,minMaxNumber buttonNumber):FSUSBDevice(id,vendorID,productID)
{
    _buttonNumber = buttonNumber;
     _elementMin = elementMin;
     _elementMax = elementMax;
     _oldValue = -1;
    _value = -2;
    _intialized =false;
    _usbDeviceManager = _manager;

    _needsDeadZone = false;
    _calibrated =false;

    _useLastValueStack = false;

    _parentID = parentID;

    if(_usbDeviceManager)
    {
        _useLastValueStack =  _usbDeviceManager->doesDeviceHaveDeviceInput(id,LastValueUp);

    }
    calibrate(currentValue,elementMin,elementMax);

    firstTime = time(nullptr);
}

void FSUSBJoyStickInputElement::setCalibrationOffsetPrecent(float offset )
{
    _calibrationOffsetPrecent = offset;
}

void FSUSBJoyStickInputElement::calibrate(physicalValueNumber currentValue, minMaxNumber elementMin, minMaxNumber elementMax )
{
    _needsDeadZone = false;
    if(!_usbDeviceManager)
        return;

    _calibrated =false;

    _elementMin = elementMin;
    _elementMax = elementMax;
    FSDeviceInput deviceType = _usbDeviceManager->lookUpDeviceInputFromUSBID(_vendorID,_productID,getJoystickID(),_elementMin,_elementMax,currentValue).getDeviceInput();

    // Combined triggers rest in the middle, like a stick axis.
    if(FS_isAxis(deviceType) || FS_isCombinedTriggers(deviceType))
   {
        const minMaxNumber middle = static_cast<minMaxNumber>((static_cast<int64_t>(_elementMin)+_elementMax)/2);
        minMaxNumber precent = static_cast<minMaxNumber>(( (float)(_elementMax + std::abs(_elementMin) ) )*_calibrationOffsetPrecent);

        // The first value may come from a stick that is already moving: some
        // controllers report nothing until something changes. Cover the middle
        // as well as that value, and only the middle when the value is too far
        // away for a stick at rest.
        const int64_t offset = static_cast<int64_t>(currentValue)-middle;
        const int64_t furthestRest = static_cast<int64_t>(precent)+precent/2;
        const minMaxNumber rest = (offset >= -furthestRest && offset <= furthestRest) ? currentValue : middle;
        _deadZoneMin = rest < middle ? rest : middle;
        _deadZoneMax = rest > middle ? rest : middle;

        _deadZoneMax= _elementMax < _deadZoneMax+precent ?  _deadZoneMax :_deadZoneMax + precent ;
        _deadZoneMin = _elementMin > _deadZoneMin-precent ? _deadZoneMin : _deadZoneMin - precent;
        _deadZoneLimitMin = _elementMin > _deadZoneMin-precent ? _deadZoneMin : _deadZoneMin - precent;
        _deadZoneLimitMax = _elementMax < _deadZoneMax+precent ? _deadZoneMax : _deadZoneMax + precent;

        _needsDeadZone = true;
   }
}

void FSUSBJoyStickInputElement::recalibrate(physicalValueNumber currentValue, minMaxNumber elementMin, minMaxNumber elementMax )
{
    calibrate(currentValue,elementMin,elementMax);
}

bool FSUSBJoyStickInputElement::isIntialized()
{
	return _intialized;
}

bool FSUSBJoyStickInputElement::getUsesLastValueStack()
{
    return _useLastValueStack;
}

bool FSUSBJoyStickInputElement::getNeedsDeadZone()
{
    return _needsDeadZone;
}

bool FSUSBJoyStickInputElement::isCalibrated()
{
    return _calibrated;
}

elementID FSUSBJoyStickInputElement::getParentJoystickId()
{
    return _parentID;
}

// Element IDs on the HID backends are (usage page << 16) | usage. On other
// backends the ID is not a HID usage; see FSUSBJoystick::describeElement.
uint16_t FSUSBJoyStickInputElement::getHIDUsage()
{
    return static_cast<uint16_t>(getJoystickID() & 0xffff);
}

uint16_t FSUSBJoyStickInputElement::getHIDUsagePage()
{
    return static_cast<uint16_t>(getJoystickID() >> 16);
}

