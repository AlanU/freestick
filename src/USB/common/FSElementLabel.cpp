/**************************************************************************
Created by Alan Uthoff on 12/20/2026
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
#include "common/FSElementLabel.h"

std::string freestick::FSElementLabel(uint16_t usagePage, uint16_t usage)
{
    if (usagePage == 0x09 && usage != 0)
        return "Button " + std::to_string(usage);
    // HID Usage Tables: Generic Desktop, Simulation Controls and Consumer pages.
    static const struct { uint16_t usagePage, usage; const char * label; } labels[] = {
        {0x01, 0x30, "X axis"}, {0x01, 0x31, "Y axis"}, {0x01, 0x32, "Z axis"}, {0x01, 0x33, "Rx axis"},
        {0x01, 0x34, "Ry axis"}, {0x01, 0x35, "Rz axis"}, {0x01, 0x36, "Slider"}, {0x01, 0x37, "Dial"},
        {0x01, 0x38, "Wheel"}, {0x01, 0x39, "Hat switch"}, {0x01, 0x3d, "Start"}, {0x01, 0x3e, "Select"},
        {0x01, 0x85, "Main menu"}, {0x01, 0x90, "D-pad up"}, {0x01, 0x91, "D-pad down"},
        {0x01, 0x92, "D-pad right"}, {0x01, 0x93, "D-pad left"}, {0x02, 0xba, "Rudder"}, {0x02, 0xbb, "Throttle"},
        {0x02, 0xc4, "Accelerator"}, {0x02, 0xc5, "Brake"}, {0x02, 0xc6, "Clutch"}, {0x02, 0xc8, "Steering"},
        {0x0c, 0xb2, "Record"}, {0x0c, 0x223, "Home"}, {0x0c, 0x224, "Back"}};
    for (const auto & entry : labels)
        if (entry.usagePage == usagePage && entry.usage == usage)
            return entry.label;
    return std::string();
}
