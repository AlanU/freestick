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
#include "USB/common/FSAutomaticMapping.h"
#include <limits>

using namespace freestick;

namespace
{
    // Element IDs: (HID usage page << 16) | usage.
    const idNumber X = 0x00010030, Y = 0x00010031, Wheel = 0x00010038, Hat = 0x00010039;
    const idNumber Start = 0x0001003d, Select = 0x0001003e, SystemMainMenu = 0x00010085;
    const idNumber DPadUpUsage = 0x00010090, DPadDownUsage = 0x00010091;
    const idNumber DPadRightUsage = 0x00010092, DPadLeftUsage = 0x00010093;
    const idNumber Accelerator = 0x000200c4, Brake = 0x000200c5, Steering = 0x000200c8;
    const idNumber ConsumerHome = 0x000c0223;

    const FSElementCapabilities * findElement(const FSMappingRequest & request, idNumber elementID)
    {
        for (const FSElementCapabilities & element : request.elements)
            if (element.elementID == elementID)
                return &element;
        return nullptr;
    }

    bool isTwoState(const FSElementCapabilities * element)
    {
        return element != nullptr && element->minimum == 0 && element->maximum == 1;
    }

    void addRange(std::vector<FSMappingEntry> & entries, idNumber elementID, minMaxNumber minimum, minMaxNumber maximum,
                  FSDeviceInput input, FSEventAction action)
    {
        FSMappingEntry entry;
        entry.elementID = elementID;
        entry.isRange = true;
        entry.minimum = minimum;
        entry.maximum = maximum;
        entry.input = input;
        entry.action = action;
        entries.push_back(entry);
    }

    void addButton(std::vector<FSMappingEntry> & entries, const FSElementCapabilities * element, FSDeviceInput input)
    {
        if (!isTwoState(element))
            return;
        FSMappingEntry entry;
        entry.elementID = element->elementID;
        entry.input = input;
        entries.push_back(entry);
    }

    bool isAnalog(const FSElementCapabilities * element)
    {
        return element != nullptr && static_cast<int64_t>(element->maximum) - element->minimum > 2;
    }
}

bool freestick::FSAddHatMapping(const FSElementCapabilities & hat, const FSDeviceInput directions[4],
                                std::vector<FSMappingEntry> & entries)
{
    const minMaxNumber lowest = std::numeric_limits<minMaxNumber>::min();
    const minMaxNumber highest = std::numeric_limits<minMaxNumber>::max();
    const int64_t steps = static_cast<int64_t>(hat.maximum) - hat.minimum + 1;
    if ((steps != 4 && steps != 8) || hat.minimum == lowest || hat.maximum == highest)
        return false;
    for (int step = 0; step < steps; ++step)
    {
        const minMaxNumber value = hat.minimum + step;
        addRange(entries, hat.elementID, value, value, directions[step * 4 / steps], FSInputPressed);
    }
    addRange(entries, hat.elementID, lowest, hat.minimum - 1, LastValueUp, FSInputRest);
    addRange(entries, hat.elementID, hat.maximum + 1, highest, LastValueUp, FSInputRest);
    return true;
}

bool freestick::FSProvideAutomaticMapping(const FSMappingRequest & request, std::vector<FSMappingEntry> & entries)
{
    bool hasDPad = false;
    const FSElementCapabilities * hat = findElement(request, Hat);
    if (hat != nullptr)
    {
        const FSDeviceInput directions[4] = {DPadUp, DPadRight, DPadDown, DPadLeft};
        hasDPad = FSAddHatMapping(*hat, directions, entries);
    }
    const FSElementCapabilities * up = findElement(request, DPadUpUsage);
    const FSElementCapabilities * down = findElement(request, DPadDownUsage);
    const FSElementCapabilities * left = findElement(request, DPadLeftUsage);
    const FSElementCapabilities * right = findElement(request, DPadRightUsage);
    if (!hasDPad && isTwoState(up) && isTwoState(down) && isTwoState(left) && isTwoState(right))
    {
        addButton(entries, up, DPadUp);
        addButton(entries, down, DPadDown);
        addButton(entries, left, DPadLeft);
        addButton(entries, right, DPadRight);
        hasDPad = true;
    }

    // X and Y are the D-pad on many controllers without sticks, so they are
    // the left stick only when the D-pad is somewhere else. A wheel's X axis
    // is its steering.
    const bool wheel = findElement(request, Wheel) != nullptr || findElement(request, Steering) != nullptr;
    const FSElementCapabilities * x = findElement(request, X);
    const FSElementCapabilities * y = findElement(request, Y);
    if (hasDPad && !wheel && isAnalog(x) && isAnalog(y))
    {
        addRange(entries, X, x->minimum, x->maximum, XAxis, FSInputChanged);
        addRange(entries, Y, y->minimum, y->maximum, YAxis, FSInputChanged);
        const FSElementCapabilities * accelerator = findElement(request, Accelerator);
        const FSElementCapabilities * brake = findElement(request, Brake);
        if (isAnalog(accelerator) && isAnalog(brake))
        {
            addRange(entries, Brake, brake->minimum, brake->maximum, Trigger1, FSInputChanged);
            addRange(entries, Accelerator, accelerator->minimum, accelerator->maximum, Trigger2, FSInputChanged);
        }
    }

    addButton(entries, findElement(request, Start), ButtonStart);
    addButton(entries, findElement(request, Select), ButtonSelect);
    addButton(entries, findElement(request, SystemMainMenu), ButtonCenter);
    addButton(entries, findElement(request, ConsumerHome), ButtonHome);
    return !entries.empty();
}
