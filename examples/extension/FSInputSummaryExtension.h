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
#include "Interfaces/IFSDeviceManager.h"
#include "Interfaces/IFSExtension.h"
#include "Interfaces/IFSJoystickListener.h"
#include "Interfaces/IFSRawInputListener.h"
#include <ostream>
#include <vector>

namespace freestick
{
    /// An example extension. While attached it prints what FreeStick knows
    /// about each controller that connects, and counts the raw values and
    /// mapped inputs each one reports, which it prints when the controller
    /// disconnects.
    ///
    /// It shows the pattern every extension follows: register listeners in
    /// attach(), remove them in detach(), and do no allocation or I/O while
    /// input is arriving.
    class FSInputSummaryExtension : public IFSExtension, public IFSJoystickListener, public IFSRawInputListener
    {
    public:
        explicit FSInputSummaryExtension(std::ostream & out);

        const char * getName() const override { return "InputSummary"; }
        bool attach(IFSDeviceManager & manager) override;
        void detach(IFSDeviceManager & manager) override;

        /// Raw values and mapped inputs counted for a connected controller
        /// (0 for one that is not connected).
        unsigned long getRawCount(idNumber deviceID) const;
        unsigned long getInputCount(idNumber deviceID) const;

        void onConnect(FSBaseEvent event) override;
        void onDisconnect(FSBaseEvent event) override;
        void onButtonDown(FSDeviceInputEvent event) override { countInput(event.getDeviceID()); }
        void onButtonUp(FSDeviceInputEvent event) override { countInput(event.getDeviceID()); }
        void onStickMove(FSDeviceInputEvent event) override { countInput(event.getDeviceID()); }
        void onUnknownChanged(FSDeviceInputEvent event) override { countInput(event.getDeviceID()); }
        void onRawInput(const FSRawInputEvent & event) override;

    private:
        struct Counts
        {
            idNumber deviceID;
            unsigned long raw;
            unsigned long inputs;
        };
        Counts * find(idNumber deviceID);
        const Counts * find(idNumber deviceID) const;
        void countInput(idNumber deviceID);
        void printCapabilities(idNumber deviceID);

        std::ostream & _out;
        IFSDeviceManager * _manager;
        std::vector<Counts> _devices;   // one entry per connected controller
    };
}
