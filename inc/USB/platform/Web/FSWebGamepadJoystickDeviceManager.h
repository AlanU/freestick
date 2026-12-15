/**************************************************************************
   Created by Alan Uthoff on 12/13/2026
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
#pragma once
#include "USB/common/FSUpdatableJoystickDeviceManager.h"
#include "USB/platform/Web/FSWebGamepadJoystick.h"
#include <map>
#include <string>
#include <vector>

namespace freestick
{
    class FSWebHIDJoystickDeviceManager;

    /**
     * Experimental browser backend for the Gamepad API (navigator.getGamepads),
     * available in Chrome, Edge, Firefox and Safari without a permission
     * prompt. Browsers list a controller only after one of its buttons is
     * pressed while the page is visible.
     *
     * The browser glue, src/USB/platform/Web/freestick_gamepad.js, is linked
     * with --post-js. update() asks it to poll the browser; it reports
     * connections, disconnections and each controller's button and axis
     * values through the C entry points at the end of the source file.
     *
     * Values are what the browser reports, already processed by the browser
     * and the system: the elements carry no HID usages. Element IDs:
     * button i is 0x100 + i and axis i is 0x200 + i when the browser uses its
     * standard gamepad mapping; 0x1100 + i and 0x1200 + i otherwise. Only
     * standard-mapping elements are assigned to FreeStick inputs; other
     * layouts stay unmapped rather than guessed.
     *
     * Element values are the browser's numbers scaled to integers: buttons
     * are 0 (released) or 1 (pressed, as the browser decides); axes and the
     * standard analog triggers are value * valueScale over -valueScale to
     * valueScale, so FreeStick's normalization returns the browser's value.
     *
     * When a WebHID manager is set (setHIDManager), a controller WebHID has
     * open is not listed twice: see reconcile().
     */
    class FSWebGamepadJoystickDeviceManager : public FSUpdatableJoystickDeviceManager
    {
    public:
        FSWebGamepadJoystickDeviceManager();
        virtual ~FSWebGamepadJoystickDeviceManager();
        void init() override;
        void update() override;

        /// The manager the browser glue talks to, or nullptr.
        static FSWebGamepadJoystickDeviceManager * active();

        /// Lets the WebHID manager's open controllers take precedence.
        void setHIDManager(const FSWebHIDJoystickDeviceManager * hidManager) { _hid = hidManager; }

        /// A buffer the glue copies names and values into.
        uint8_t * buffer(int size);

        void gamepadConnected(int handle, bool identified, vendorIDType vendorID, productIDType productID,
                              const char * name, bool standardMapping, int buttonCount, int axisCount,
                              bool forceFeedback);
        void gamepadDisconnected(int handle);
        /// values: for each button its value then 1 or 0 for pressed, then
        /// each axis value.
        void gamepadState(int handle, const float * values, int buttonCount, int axisCount);

        FSUSBElementInfoMap lookUpDeviceInputFromUSBID(vendorIDType vendorUSBID, productIDType productUSBID,
                                                       idNumber controlID, minMaxNumber min, minMaxNumber max,
                                                       physicalValueNumber value,
                                                       bool forceAnalogLookup = false) override;
        bool doesDeviceHaveDeviceInput(idNumber deviceID, FSDeviceInput inputToLookFor) override;

        /// The FreeStick input of a standard-mapping element, or LastInput.
        static FSDeviceInput standardInput(idNumber elementID);

        /// Scale of axis and trigger element values.
        static const minMaxNumber valueScale = 32767;

        enum ElementBase { StandardButton = 0x100, StandardAxis = 0x200,
                           OtherButton = 0x1100, OtherAxis = 0x1200 };

        /**
         * Which controllers are listed. A browser gamepad is hidden when the
         * WebHID manager has at least as many controllers open with its
         * vendor and product ID as the browser lists gamepads with them:
         * then every such physical controller is already listed through
         * WebHID. With fewer, the pairs cannot be told apart (two identical
         * controllers look the same to both APIs), so the gamepads stay
         * listed and are marked mayDuplicateHIDDevice. Gamepads without IDs
         * are always listed. A listed gamepad whose mark changes is removed
         * and added again, so listeners see the new description.
         */
        void reconcile();

        /**
         * Pairs browser gamepads with the WebHID controller they are, for
         * gamepads without IDs and for identical controllers, which IDs
         * cannot tell apart (reconcile() handles the rest by ID). A press changes the buttons of both copies of one
         * controller at almost the same time, so each time a gamepad's
         * buttons change, the WebHID controller whose buttons or hat changed
         * within pairWindow milliseconds (if exactly one did) is evidence.
         * pairMatches times in a row the same controller pairs them; as many
         * changes in a row without it undo the pairing. A paired gamepad is
         * hidden while its WebHID controller is open and mapped, and marked
         * mayDuplicateHIDDevice while it is not mapped.
         */
        void pair();
        static constexpr double pairWindow = 80;
        static const int pairMatches = 3;

    private:
        struct Pad
        {
            bool identified;
            vendorIDType vendorID;
            productIDType productID;
            std::string name;
            bool standardMapping;
            int buttonCount;
            int axisCount;
            bool forceFeedback;
            idNumber deviceID;  // 0 while not listed
            bool mayDuplicate;  // as listed
            bool seen;          // first values received
            std::vector<float> lastValues;
            // Pairing by input (pair()): when the buttons changed (0 when
            // no change waits), the WebHID controller (handle) seen with it,
            // how often in a row, and the paired controller (0: none).
            double buttonChange = 0;
            int candidate = 0;
            int matches = 0;
            int mismatches = 0;
            int pairedHID = 0;
        };
        void list(int handle, Pad & pad);
        void unlist(Pad & pad);
        void apply(Pad & pad, const float * values, int buttonCount, int axisCount);
        std::map<int, Pad> _pads;
        std::vector<uint8_t> _buffer;
        const FSWebHIDJoystickDeviceManager * _hid = nullptr;
    };
}
