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
#include <cstdint>

/// The extension interface version this header describes. The major part
/// (upper 16 bits) changes when IFSExtension or IFSDeviceManager change
/// incompatibly; a manager refuses extensions built for another major
/// version.
#define FREESTICK_EXTENSION_INTERFACE_VERSION 0x00010000u

namespace freestick
{
    class IFSDeviceManager;

    /// A statically registered extension: code, in the application or a
    /// separately maintained library, that a FreeStick device manager
    /// attaches and detaches. An extension uses the manager's public
    /// interface: it registers listeners (IFSJoystickListener,
    /// IFSRawInputListener) and mapping providers in attach() and removes
    /// them in detach(). FreeStick works the same with no extensions.
    ///
    /// Ownership: the application owns the extension object. It must stay
    /// alive while registered.
    ///
    /// Threading: registration, attach(), detach() and every callback happen
    /// on the manager's owner thread (the thread that calls init() and
    /// update()).
    ///
    /// Errors: attach() returns false to decline; the manager logs it and
    /// does not register the extension. Extensions must not throw.
    class IFSExtension
    {
    public:
        virtual ~IFSExtension() {}
        /// The FREESTICK_EXTENSION_INTERFACE_VERSION the extension was built
        /// with. Do not override.
        virtual uint32_t getInterfaceVersion() const { return FREESTICK_EXTENSION_INTERFACE_VERSION; }
        /// A short name for log messages.
        virtual const char * getName() const = 0;
        /// Called when the extension is added. Return false to decline;
        /// anything registered so far must then be removed again.
        virtual bool attach(IFSDeviceManager & manager) = 0;
        /// Called when the extension is removed, or when the manager is
        /// destroyed with the extension still added. Remove everything
        /// attach() registered.
        virtual void detach(IFSDeviceManager & manager) = 0;
    };
}
