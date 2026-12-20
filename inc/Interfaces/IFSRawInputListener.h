/**************************************************************************
Created by Alan Uthoff on 12/19/2026
Copyright (C) 2026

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
#include "common/FSTypes.h"
#include "common/FSTimestamp.h"
#include "common/FSCapabilities.h"

namespace freestick
{
    /// One value a controller element reported, before FreeStick maps or
    /// normalizes it.
    struct FSRawInputEvent
    {
        idNumber deviceID;
        idNumber elementID;
        physicalValueNumber value;
        minMaxNumber minimum;
        minMaxNumber maximum;
        /// FSInfoHardware: the value from the device's report.
        /// FSInfoPlatform: a value a platform API processed (for example the
        /// browser's Gamepad API), scaled to an integer by FreeStick.
        FSInfoSource valueSource;
        /// When the platform received the input, where the backend knows it.
        FSTimestamp sourceTimestamp;
    };

    /// Receives element values as backends read them, before mapping, dead
    /// zones and normalization. Mapped, normalized input still arrives
    /// through IFSJoystickListener.
    ///
    /// Called on the manager's owner thread, inside update() or the platform
    /// callback that reported the value. Backends that only receive processed
    /// values (Apple GameController, Android) do not report raw values.
    /// Implementations must return quickly, must not throw, and must not
    /// destroy the manager. They may add or remove raw input listeners; a
    /// listener removed during a call receives no further events.
    class IFSRawInputListener
    {
    public:
        virtual ~IFSRawInputListener() {}
        virtual void onRawInput(const FSRawInputEvent & event) = 0;
    };
}
