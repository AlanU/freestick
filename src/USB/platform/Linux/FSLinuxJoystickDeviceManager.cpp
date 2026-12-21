/**************************************************************************
   Created by Alan Uthoff on 12/21/2026
   Copyright (C) 2026.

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
#include "USB/platform/Linux/FSLinuxJoystickDeviceManager.h"
#include "USB/platform/Linux/FSLinuxHIDJoystickDeviceManager.h"
#include "USB/platform/Linux/FSLinuxEvdevJoystickDeviceManager.h"

using namespace freestick;

FSLinuxJoystickDeviceManager::FSLinuxJoystickDeviceManager()
    : FSLinuxJoystickDeviceManager(new FSLinuxHIDJoystickDeviceManager, new FSLinuxEvdevJoystickDeviceManager)
{
}

FSLinuxJoystickDeviceManager::FSLinuxJoystickDeviceManager(FSLinuxHIDJoystickDeviceManager * hid,
                                                           FSLinuxEvdevJoystickDeviceManager * evdev)
{
    evdev->setHIDManager(hid);
    managers.reserve(2);
    managers.push_back(unique_ptr_of_managers(hid));
    managers.push_back(unique_ptr_of_managers(evdev));
}

FSLinuxJoystickDeviceManager::~FSLinuxJoystickDeviceManager()
{
    // evdev refers to the hidraw manager: release it first.
    while (!managers.empty())
        managers.pop_back();
}
