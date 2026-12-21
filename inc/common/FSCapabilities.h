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
#include "Interfaces/IFSDevice.h"
#include <string>
#include <vector>

namespace freestick
{
    /// Where a piece of controller information comes from. Applications can
    /// tell what the hardware itself reported from what a platform API
    /// processed, what a mapping says, and what is not known.
    enum FSInfoSource
    {
        FSInfoUnknown = 0,     ///< not known: the platform does not report it; the value is not meaningful
        FSInfoHardware = 1,    ///< read from the device itself (USB IDs, HID report descriptor)
        FSInfoPlatform = 2,    ///< reported by the operating system's or browser's controller API, possibly processed
        FSInfoMapping = 3,     ///< from a FreeStick mapping
        FSInfoObserved = 4,    ///< inferred from input seen so far; not confirmed by the device
        FSInfoSubstitute = 5   ///< a fixed value FreeStick uses in place of one the platform does not give; not the device's
    };

    /// The platform API a controller is read through.
    enum FSInputAPI
    {
        FSInputAPIUnknown = 0,
        FSInputAPIIOHID = 1,          ///< macOS IOKit HID
        FSInputAPIGameController = 2, ///< Apple GameController framework
        FSInputAPIXInput = 3,         ///< Windows XInput
        FSInputAPIDirectInput = 4,    ///< Windows DirectInput
        FSInputAPIAndroid = 5,        ///< Android input devices
        FSInputAPIWebHID = 6,         ///< the browser's WebHID API
        FSInputAPIWebGamepad = 7,     ///< the browser's Gamepad API
        FSInputAPIHIDRaw = 8,         ///< Linux hidraw (/dev/hidrawN)
        FSInputAPIEvdev = 9           ///< Linux evdev (/dev/input/eventN): the kernel driver's events
    };

    /// The kind of a physical control (element).
    enum FSElementKind
    {
        FSElementUnknown = 0,
        FSElementButton = 1,  ///< two states
        FSElementAxis = 2,    ///< a range of values (sticks, sliders, wheels, pedals)
        FSElementHat = 3,     ///< a hat switch: one value per direction
        FSElementTrigger = 4  ///< an analog trigger, where the platform says so
    };

    /// Where a controller's mapping (its logical inputs) comes from. Listed in
    /// the order FreeStick resolves them: an application mapping replaces a
    /// built-in one, providers are asked only when neither exists, and the
    /// last two are used only when nothing else has a mapping.
    enum FSMappingSource
    {
        FSMappingNone = 0,        ///< no mapping: elements are reported as unknown inputs with their values
        FSMappingApplication = 1, ///< added at runtime with addMapping
        FSMappingBuiltIn = 2,     ///< one of FreeStick's built-in mappings
        FSMappingPlatform = 3,    ///< the platform API names the controls (GameController, XInput, Android, the browser's standard gamepad)
        FSMappingProvider = 4,    ///< supplied by a registered IFSMappingProvider
        FSMappingCommunity = 5,   ///< from the community list (SDL_GameControllerDB); not checked by FreeStick
        FSMappingAutomatic = 6    ///< made from the controller's own description: only the controls it makes clear
    };

    /// The mappings FreeStick uses for controllers nothing else has a mapping
    /// for (flags; see IFSDeviceManager::setFallbackMappings).
    enum FSFallbackMappings
    {
        FSFallbackNone = 0,
        FSFallbackCommunity = 1, ///< FSMappingCommunity
        FSFallbackAutomatic = 2, ///< FSMappingAutomatic
        FSFallbackAll = 3
    };

    /// What FreeStick knows about a connected controller. Each value comes
    /// with its source; a value whose source is FSInfoUnknown is not
    /// meaningful.
    struct FSDeviceCapabilities
    {
        idNumber deviceID = 0;
        FSInputAPI api = FSInputAPIUnknown;

        vendorIDType vendorID = 0;
        FSInfoSource vendorIDSource = FSInfoUnknown;
        productIDType productID = 0;
        FSInfoSource productIDSource = FSInfoUnknown;

        std::string name;          ///< the controller's display name (empty when unknown)
        std::string vendorName;
        FSInfoSource vendorNameSource = FSInfoUnknown;
        std::string productName;
        FSInfoSource productNameSource = FSInfoUnknown;

        /// Physical controls by kind, counted from the elements FreeStick
        /// knows. elementsSource says where the element list comes from.
        unsigned int buttonCount = 0;
        unsigned int axisCount = 0;
        unsigned int hatCount = 0;
        unsigned int triggerCount = 0;
        unsigned int unknownCount = 0;
        FSInfoSource elementsSource = FSInfoUnknown;

        /// The logical inputs the controller's mapping gives it.
        std::vector<FSDeviceInput> inputs;
        FSMappingSource mappingSource = FSMappingNone;

        /// Rumble, from the existing rumble queries: getForceFeedbackSupport()
        /// and getVibrationSupport() (FSVibrationSupport flags).
        bool forceFeedback = false;
        unsigned int vibrationSupport = 0;
        /// Where raw values in IFSRawInputListener events come from:
        /// FSInfoHardware for values from the device's reports,
        /// FSInfoPlatform for values a platform API processed, FSInfoUnknown
        /// when the controller sends no raw values.
        FSInfoSource rawValueSource = FSInfoUnknown;
    };

    /// What FreeStick knows about one physical control of a controller.
    struct FSElementCapabilities
    {
        idNumber elementID = 0;
        FSElementKind kind = FSElementUnknown;
        FSInfoSource kindSource = FSInfoUnknown;

        /// The range of the element's values. FSInfoHardware: the device's
        /// logical minimum and maximum. FSInfoPlatform: FreeStick's integer
        /// scaling of values a platform API reports.
        minMaxNumber minimum = 0;
        minMaxNumber maximum = 0;
        FSInfoSource rangeSource = FSInfoUnknown;

        /// HID usage page and usage, where the platform reports them.
        uint16_t usagePage = 0;
        uint16_t usage = 0;
        FSInfoSource usageSource = FSInfoUnknown;

        /// The logical inputs this element is mapped to (several for a hat
        /// switch), and where the mapping comes from. Empty when unmapped.
        std::vector<FSDeviceInput> inputs;
        FSMappingSource mappingSource = FSMappingNone;

        /// The element has reported a value since the controller connected.
        bool hasReportedValue = false;
    };
}
