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
#include <cstddef>
#include <vector>

namespace freestick
{
    class FSBaseDevice;
    class IFSJoystickListener;
    class IFSRawInputListener;
    class IFSMappingProvider;
    class IFSExtension;

    /// The interface every FreeStick device manager implements, whichever
    /// backends it combines (FreeStickDeviceManager is the one for the
    /// platform being built). Extensions and language bindings use this
    /// interface rather than a platform's manager class.
    ///
    /// Threading: a manager belongs to one owner thread: the thread that
    /// calls init() and update(). Every call, and every listener, provider
    /// and extension callback, happens on that thread. FreeStick takes no
    /// locks. On Apple platforms and Android the owner thread is the main
    /// thread.
    class IFSDeviceManager
    {
    public:
        virtual ~IFSDeviceManager() {}

        virtual void init() = 0;
        /// Reads new input on backends that poll; call it regularly (for
        /// example once per frame). Backends driven by platform callbacks do
        /// nothing here.
        virtual void update() = 0;

        /// The IDs of the connected controllers, in ascending order.
        virtual void getDeviceIDs(std::vector<idNumber> & deviceIDs) = 0;
        virtual const FSBaseDevice * getDevice(idNumber deviceID) = 0;
        /// What FreeStick knows about a connected controller, and about each
        /// of its elements. False when no such controller is connected.
        virtual bool getDeviceCapabilities(idNumber deviceID, FSDeviceCapabilities & capabilities) = 0;
        virtual bool getElementCapabilities(idNumber deviceID, std::vector<FSElementCapabilities> & elements) = 0;

        /// Mapped, normalized input and connection events.
        virtual void ListenForAllJoysticksForEventTypes(unsigned int eventFlags, IFSJoystickListener & listener) = 0;
        virtual void UnListenForAllJoysticksForEventTypes(unsigned int eventFlags, IFSJoystickListener & listener) = 0;
        /// Element values before mapping and normalization (see IFSRawInputListener).
        virtual void addRawInputListener(IFSRawInputListener & listener) = 0;
        virtual void removeRawInputListener(IFSRawInputListener & listener) = 0;

        /// Add or replace the mapping of a two-state element (a button).
        virtual void addMapping(vendorIDType vendorID, productIDType productID, idNumber elementID, FSDeviceInput input) = 0;
        /// Add or replace the mapping of the values min..max of an element.
        virtual void addMapping(vendorIDType vendorID, productIDType productID, idNumber elementID,
                                minMaxNumber min, minMaxNumber max, FSDeviceInput input, FSEventAction action) = 0;
        /// Remove every mapping of a vendor and product ID, built-in ones included.
        virtual void removeMappings(vendorIDType vendorID, productIDType productID) = 0;
        /// Where the mapping for a vendor and product ID comes from, on the
        /// backends that use FreeStick's mapping tables.
        virtual FSMappingSource getMappingSource(vendorIDType vendorID, productIDType productID) = 0;
        virtual void addMappingProvider(IFSMappingProvider & provider) = 0;
        virtual void removeMappingProvider(IFSMappingProvider & provider) = 0;
        /// Which mappings to use for controllers nothing else has a mapping
        /// for: FSFallbackMappings flags, FSFallbackAll by default.
        /// Connected controllers follow a change straight away.
        virtual void setFallbackMappings(unsigned int fallbacks) = 0;
        /// Uses another copy of the community list, such as a newer one the
        /// application downloaded, in place of the one bundled with
        /// FreeStick: the text of SDL_GameControllerDB's gamecontrollerdb.txt.
        /// The text is not kept. Connected controllers follow straight away.
        /// Returns how many controllers the list has; 0, with the current
        /// list kept, when the text has no usable entry.
        virtual size_t loadCommunityMappings(const char * text, size_t length) = 0;

        /// Rumble, where the controller supports it (see FSUSBJoystick).
        virtual void vibrateController(idNumber deviceID) = 0;
        virtual void stopVibratingController(idNumber deviceID) = 0;
        virtual bool vibrateControllerMotors(idNumber deviceID, float weakMotor, float strongMotor,
                                             unsigned int durationMilliseconds) = 0;

        /// Static extensions (see IFSExtension). addExtension returns false
        /// when the extension was built for another interface version or
        /// declined in attach().
        virtual bool addExtension(IFSExtension & extension) = 0;
        virtual void removeExtension(IFSExtension & extension) = 0;
    };
}
