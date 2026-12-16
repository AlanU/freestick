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
#include "USB/common/FSMultJoystickDeviceManger.h"
#include "Interfaces/IFSJoystickListener.h"
namespace freestick
{
    class FSUSBMacOSXJoystickDeviceManager;

    /// A HID element of a controller as IOHID reports it.
    struct FSMacHIDElementInfo
    {
        idNumber elementID = 0;           ///< (usage page << 16) | usage
        minMaxNumber logicalMin = 0;
        minMaxNumber logicalMax = 0;
        bool hasValue = false;            ///< a value has been received
        physicalValueNumber value = 0;    ///< the last raw value
    };

    class FSMacOSXJoystickDeviceManager : public FSMultJoystickDeviceManger
    {
       public:
        FSMacOSXJoystickDeviceManager();
        void update() override;
        virtual ~FSMacOSXJoystickDeviceManager();

        /// For a controller listed through GameController: the IOHID element
        /// of the same physical controller that gives input, with its logical
        /// range and last raw value, which GameController does not report.
        /// IOHID reads such controllers without listing them. False when the
        /// controller is not listed through GameController, IOHID does not
        /// decode its reports, or its HID mapping has no element for input.
        bool getPairedHIDElement(idNumber deviceID, FSDeviceInput input, FSMacHIDElementInfo & info);

       private:
        FSUSBMacOSXJoystickDeviceManager * _hidManager = nullptr; // owned by managers
    };
}
