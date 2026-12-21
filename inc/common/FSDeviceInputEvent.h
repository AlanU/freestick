/**************************************************************************
Created by Alan Uthoff on 10/30/2013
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
#include "../baseClasses/FSBaseEvent.h"
#include "../Interfaces/IFSDevice.h"
const float MAX_EVENT_VALUE = 1;
const float MIN_EVENT_VALUE = -1;
namespace freestick {

    class FSDeviceInputEvent : public FSBaseEvent
    {
    private:
        float _oldValue;
        float _newValue;
        unsigned int _controlID;
        FSDeviceInput _inputType;

    protected:
        FSDeviceInputEvent();
    public:
        FSDeviceInputEvent(FreeStickEventType eventType,FSEventAction eventAction,unsigned int timeStamp,idNumber deviceID,unsigned int controlID,float oldValue,float newValue,FSDeviceInput inputType) ;
        float getOldInputValue()const { return _oldValue;}
        /// The control's value, from MIN_EVENT_VALUE to MAX_EVENT_VALUE. A
        /// stick is -1 (left, up) to 1. A trigger is 1 fully pressed and -1 at
        /// rest, or usually 0 at rest through Apple Game Controller and
        /// browsers' Gamepad API. Buttons are normally 1 when pressed, and -1
        /// or 0 when released, but Apple Game Controller reports how hard a
        /// pressure-sensitive button is pressed, from 0 to 1, and a D-pad
        /// direction read from a hat switch can have any value: use
        /// getEventAction().
        float getNewInputValue()const { return _newValue;}
        int getControlID()const { return _controlID;}
        FSDeviceInput getInputType() const { return _inputType;}
    };

};

