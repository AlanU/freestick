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

#pragma once
#include "Interfaces/IFSMappingProvider.h"
#include <vector>

namespace freestick
{
    /// Adds the D-pad directions of a hat switch: the first value is up, then
    /// clockwise, in four or eight steps; any other value is at rest.
    /// Diagonals count as the direction before them, clockwise, as in
    /// FreeStick's other hat mappings. False when the hat has another range.
    bool FSAddHatMapping(const FSElementCapabilities & hat, const FSDeviceInput directions[4],
                         std::vector<FSMappingEntry> & entries);

    /// A mapping made from what a controller's own description says, for a
    /// controller nothing else has a mapping for. Only controls whose meaning
    /// is certain enough: a hat switch or D-pad buttons, X and Y as the left
    /// stick when the D-pad is elsewhere, Start, Select, Home and the main menu
    /// button by their HID usages, and an accelerator and brake used as
    /// triggers. Numbered buttons say nothing about where they are, so they
    /// stay unmapped. False when nothing is certain.
    bool FSProvideAutomaticMapping(const FSMappingRequest & request, std::vector<FSMappingEntry> & entries);
}
