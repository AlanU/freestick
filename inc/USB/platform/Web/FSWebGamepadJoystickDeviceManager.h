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
        void setHIDManager(FSWebHIDJoystickDeviceManager * hidManager) { _hid = hidManager; }

        /// A buffer the glue copies names and values into.
        uint8_t * buffer(int size);

        /// xinput: the browser reads the controller through XInput (on
        /// Windows), so its vibration is offered whether the controller has
        /// motors or not (see FSWebGamepadJoystick::isRumbleUnconfirmed).
        void gamepadConnected(int handle, bool identified, vendorIDType vendorID, productIDType productID,
                              const char * name, bool standardMapping, int buttonCount, int axisCount,
                              bool forceFeedback, bool xinput = false);
        void gamepadDisconnected(int handle);
        /// values: for each button its value then 1 or 0 for pressed, then
        /// each axis value.
        /// timestamp: the gamepad's timestamp, in milliseconds on the page's
        /// performance.now() clock (0 when the browser gives none).
        void gamepadState(int handle, const float * values, int buttonCount, int axisCount, double timestamp);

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
         * Which controllers are listed, and how. A browser gamepad paired
         * with an open WebHID controller (see pair()) is hidden when
         * FreeStick maps that controller, and otherwise listed as
         * ListedThroughHID: the same controller, still usable through the
         * browser's mapping. Without a pairing, a gamepad is hidden when the
         * WebHID manager has at least as many mapped controllers open with
         * its vendor and product ID as the browser lists gamepads with them
         * (every such controller is already listed through WebHID). Any
         * other gamepad is MayBeListedThroughHID while an open WebHID
         * controller that is not paired with another gamepad could be it
         * (by IDs when it has them), and NotListedThroughHID otherwise.
         * Windows' XInput HID view of a controller (see
         * FSWebHIDJoystickDeviceManager::deviceAdded) has no mapping and
         * lacks inputs the browser's XInput copy has: once a gamepad is
         * paired with it by presses or IDs, the WebHID controller is hidden
         * (FSWebHIDJoystickDeviceManager::setHidden) and the gamepad is
         * NotListedThroughHID; when the pairing ends, both return. A gamepad
         * the browser gave no IDs takes the IDs of the WebHID controller it
         * is paired with by presses (FSWebGamepadJoystick::setPairedIDs)
         * until the pairing ends. When
         * a listed gamepad's listing or a WebHID controller's rumble changes,
         * listeners see the controller described again (a disconnect and a
         * connect with the same ID).
         */
        void reconcile();

        /**
         * Pairs browser gamepads with the WebHID controller they are:
         * - IDs: an identified gamepad and the only open WebHID controller
         *   with its IDs, when the browser lists one gamepad with them.
         * - Name: a gamepad without IDs and the only open WebHID controller
         *   with the same product name, when no other gamepad without IDs
         *   has that name. The next press confirms it; a press the WebHID
         *   controller does not share undoes it.
         * - Presses: a press changes the buttons of both copies of one
         *   controller at almost the same time, so each time a gamepad's
         *   buttons change, the WebHID controller whose buttons or hat
         *   changed within pairWindow milliseconds (if exactly one did) is
         *   evidence. pairMatches times in a row the same controller pairs
         *   them; as many changes in a row without it undo the pairing.
         *   With the standard mapping the triggers (buttons 6 and 7) and
         *   Home (16) are not evidence: a WebHID copy may report the
         *   triggers as an axis and may have no Home button (Windows'
         *   HID view of XInput controllers has neither).
         * pairMatches changes in a row with no WebHID change mark a gamepad
         * as none of the open WebHID controllers, until another one opens.
         * When a WebHID controller opens, the count starts again: changes
         * from before it opened are no evidence against it.
         * A paired gamepad with vibration also rumbles its WebHID copy.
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
            bool xinput = false; // read through XInput (gamepadConnected)
            idNumber deviceID;  // 0 while not listed
            FSWebGamepadJoystick::HIDListing listing; // as listed
            bool seen;          // first values received
            std::vector<float> lastValues;
            // Pairing (pair(), reconcile()); WebHID controllers are handles,
            // 0 for none. When the buttons changed (0 when no change waits),
            // the controller seen with it and how often in a row, the
            // controller paired by presses, by IDs or by name, a name pairing
            // a press undid, and the result (pairing).
            double buttonChange = 0;
            int candidate = 0;
            int matches = 0;
            int mismatches = 0;
            int pairedHID = 0;
            int idHID = 0;
            int namedHID = 0;
            int refusedHID = 0;
            int pairing = 0;
            // The WebHID view this gamepad replaces (replacedHID()) and the
            // device ID it had while listed.
            int replacedView = 0;
            idNumber replacedViewID = 0;
            // Changes in a row with no WebHID change since a WebHID
            // controller last opened (distinctOpened: openedCount() then);
            // distinct: none of the open controllers.
            int misses = 0;
            bool distinct = false;
            unsigned int distinctOpened = 0;
            int rumbleHID = 0; // the WebHID controller rumbling through this gamepad
        };
        int onlyHIDWithIDs(const Pad & pad) const;
        int onlyHIDNamed(int handle, const Pad & pad) const;
        bool unclaimedHID(int handle, const Pad & pad) const;
        /// The WebHID controller with Windows' XInput HID layout this gamepad
        /// is paired with (by presses or IDs), which reconcile() hides; or 0.
        int replacedHID(const Pad & pad) const;
        /// Gives a gamepad without IDs the IDs of the WebHID controller it
        /// is paired with, or removes them; true when they changed.
        bool applyPairedIDs(const Pad & pad, FSWebGamepadJoystick * joystick) const;
        /// Records the WebHID view the pad replaces (replacedHID()) on the
        /// pad and its joystick; true when the joystick's changed.
        bool applyReplacedView(Pad & pad, FSWebGamepadJoystick * joystick);
        void linkRumble(int handle, Pad & pad);
        void describeAgain(idNumber deviceID);
        void list(int handle, Pad & pad);
        void unlist(Pad & pad);
        void apply(Pad & pad, const float * values, int buttonCount, int axisCount);
        std::map<int, Pad> _pads;
        std::vector<uint8_t> _buffer;
        FSWebHIDJoystickDeviceManager * _hid = nullptr;
    };
}
