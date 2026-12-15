/**************************************************************************
Created by Alan Uthoff on 10/24/2013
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
#include "../Interfaces/IFSEvent.h"
#include "../common/FSTimestamp.h"

namespace freestick
{
    class FSBaseEvent : public IFSEvent
    {
    private:
        unsigned int _timeStamp;
        idNumber _deviceID;
        FreeStickEventType _eventType;
        FSEventAction _eventAction;
        FSTimestamp _sourceTimestamp;
    protected:
        FSBaseEvent();
    public:

         FSBaseEvent(FreeStickEventType eventType,FSEventAction eventAction,unsigned int timeStamp,idNumber deviceID);
         virtual unsigned int getTimeStamp() {return _timeStamp;}
         virtual FSEventAction getEventAction() {return _eventAction;}
         virtual FreeStickEventType getEventType() {return _eventType;}
         unsigned int getDeviceID() const {return _deviceID;}
         /// When the platform received the input, on the platform's clock
         /// (getTimeStamp() is wall-clock seconds when FreeStick made the event).
         const FSTimestamp & getSourceTimestamp() const {return _sourceTimestamp;}
         void setSourceTimestamp(const FSTimestamp & timestamp) {_sourceTimestamp = timestamp;}
    };

}
