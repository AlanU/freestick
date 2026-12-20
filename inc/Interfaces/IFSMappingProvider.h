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
#include "common/FSCapabilities.h"
#include "Interfaces/IFSEvent.h"
#include <vector>

namespace freestick
{
    /// One mapping entry: a two-state element (a button) or a value range of
    /// an element (sticks, triggers, hat switch values), as addMapping takes
    /// them.
    struct FSMappingEntry
    {
        idNumber elementID = 0;
        bool isRange = false;           ///< false: a two-state element; minimum, maximum and action are ignored
        minMaxNumber minimum = 0;
        minMaxNumber maximum = 0;
        FSDeviceInput input = Unknown;
        FSEventAction action = FSInputChanged;
    };

    /// What a mapping provider is asked about: a controller FreeStick has no
    /// mapping for, with the elements its backend lists.
    struct FSMappingRequest
    {
        vendorIDType vendorID = 0;
        productIDType productID = 0;
        FSDeviceCapabilities device;
        std::vector<FSElementCapabilities> elements;
    };

    /// Supplies mappings for controllers FreeStick has no mapping for.
    ///
    /// FreeStick resolves a controller's mapping in this order:
    ///   1. a mapping the application added with addMapping;
    ///   2. a built-in FreeStick mapping, or the platform's own mapping
    ///      (Apple GameController, XInput, Android, the browser's standard
    ///      gamepad layout);
    ///   3. registered mapping providers, in registration order;
    ///   4. the community list of controllers (FSMappingCommunity);
    ///   5. a mapping made from the controller's own description, for the
    ///      controls it makes clear (FSMappingAutomatic);
    ///   6. no mapping: elements are reported as unknown inputs.
    /// IFSDeviceManager::setFallbackMappings turns steps 4 and 5 off.
    /// A provider is asked once, when a controller connects whose vendor and
    /// product ID have no mapping yet, and only on backends that use
    /// FreeStick's mapping tables. Its entries are applied as if added with
    /// addMapping and reported with FSMappingProvider as their source. An
    /// application mapping added later replaces them.
    ///
    /// Called on the manager's owner thread. Must not throw.
    class IFSMappingProvider
    {
    public:
        virtual ~IFSMappingProvider() {}
        /// A short name for log messages.
        virtual const char * getName() const = 0;
        /// Fill entries and return true to supply a mapping. Return false
        /// (entries are then ignored) to let the next provider answer.
        virtual bool provideMapping(const FSMappingRequest & request, std::vector<FSMappingEntry> & entries) = 0;
    };
}
