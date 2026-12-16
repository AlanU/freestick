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
#include "USB/platform/Web/FSWebHIDJoystick.h"
#include <cmath>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace freestick
{
    /// One input report field of a WebHID controller (see
    /// FSWebHIDJoystickDeviceManager::findElement): its element ID
    /// ((usage page << 16) | usage), logical range and last value.
    struct FSWebHIDElementInfo
    {
        idNumber elementID = 0;
        minMaxNumber logicalMin = 0;
        minMaxNumber logicalMax = 0;
        bool hasValue = false; ///< a report has been received
        physicalValueNumber value = 0;
    };

    /// A browser time in milliseconds on the page's performance.now() clock,
    /// as a source time (unavailable when the browser gives 0).
    inline FSTimestamp browserTimestamp(double milliseconds, FSTimestampSource source)
    {
        FSTimestamp time;
        if (milliseconds > 0 && std::isfinite(milliseconds))
        {
            time.nanoseconds = static_cast<int64_t>(milliseconds * 1e6);
            time.source = source;
            time.domain = FSClockBrowserPerformance;
        }
        return time;
    }

    /**
     * Experimental browser backend (Emscripten + WebHID; Chrome and Edge).
     *
     * The browser glue, src/USB/platform/Web/freestick_webhid.js, is linked
     * into the module with --post-js. It opens HID game controllers the user
     * has granted, sends each one's input report layout to deviceAdded() and
     * forwards every input report to inputReport(). The manager decodes the
     * report fields and feeds them through the same element and mapping code
     * as the macOS HID backend; element IDs are (usage page << 16) | usage.
     *
     * Everything runs on the browser's main thread, so the backend has no
     * threads or locks. Only one manager may be active in a module.
     */
    class FSWebHIDJoystickDeviceManager : public FSUpdatableJoystickDeviceManager
    {
    public:
        FSWebHIDJoystickDeviceManager();
        virtual ~FSWebHIDJoystickDeviceManager();
        virtual void init();
        virtual void update();
        /// Dispatches every change, as FSUSBJoystickDeviceManager does; the
        /// first report already calibrated the element (see inputReport).
        void updateEvents(idNumber joystickDeviceID, FSUSBJoyStickInputElement * elementDevice,
                          physicalValueNumber elementValue) override;

        /// Open controllers with this vendor and product ID. With mappedOnly,
        /// only when FreeStick has a mapping for that vendor and product ID.
        unsigned int countDevices(vendorIDType vendorID, productIDType productID,
                                  bool mappedOnly = false) const;

        /// The open controller (its handle) whose buttons or hat switch
        /// changed within window milliseconds of time (emscripten_get_now()):
        /// 0 when none did, -1 when several did. Sticks, triggers and vendor
        /// data are not counted: they change without a press. Used to pair
        /// browser gamepads that have no IDs (see
        /// FSWebGamepadJoystickDeviceManager::pair()).
        int buttonsChangedNear(double time, double window) const;
        /// Whether the controller with this handle is open.
        bool isOpen(int handle) const;
        /// Whether the controller with this handle is open and FreeStick has
        /// a mapping for its vendor and product ID.
        bool isMapped(int handle) const;
        /// The handle of the next open controller after this handle, or 0
        /// when there is none; nextHandle(0) is the first.
        int nextHandle(int after) const;
        /// Whether the open controller with this handle has these IDs.
        bool hasIDs(int handle, vendorIDType vendorID, productIDType productID) const;
        /// The IDs of the open controller with this handle; false when none
        /// is open.
        bool getIDs(int handle, vendorIDType & vendorID, productIDType & productID) const;
        /// Whether the open controller with this handle has this product
        /// name (not empty; surrounding spaces ignored).
        bool hasName(int handle, const std::string & name) const;
        /// Changes each time a controller opens.
        unsigned int openedCount() const { return _opened; }
        /// Rumble for the controller with this handle goes through this
        /// browser gamepad (the Gamepad API glue's handle), paired by
        /// FSWebGamepadJoystickDeviceManager; 0 undoes it. When its rumble
        /// support changes, listeners see the controller described again.
        void setRumbleGamepad(int handle, int gamepadHandle);
        /// Whether the open controller with this handle has Windows' XInput
        /// HID layout (see deviceAdded).
        bool hasXInputLayout(int handle) const;
        /// The device ID of the open controller with this handle while it is
        /// listed; 0 while hidden or when no controller has the handle.
        idNumber listedDeviceID(int handle) const;
        /// The input report field of the open controller with this handle
        /// that its mapping gives input (a two-state element, or a range;
        /// combined triggers give both triggers), listed or hidden: its
        /// element ID, logical range and last value. False when none.
        bool findElement(int handle, FSDeviceInput input, FSWebHIDElementInfo & info) const;
        /// Hides the open controller with this handle from listeners, or
        /// lists it again. A hidden controller stays open: its reports still
        /// count for buttonsChangedNear(), and it is still counted by
        /// isOpen(), countDevices() and the other queries. Hiding sends a
        /// disconnect; listing it again sends a connect with a new device ID.
        /// FSWebGamepadJoystickDeviceManager hides Windows' XInput HID view
        /// of a controller once it is paired with the browser's XInput copy.
        void setHidden(int handle, bool hidden);

        /// The manager the browser glue talks to, or nullptr.
        static FSWebHIDJoystickDeviceManager * active();

        /// A buffer the glue copies device information and reports into. It
        /// grows only when a larger size is asked for.
        uint8_t * buffer(int size);

        /// items: for each input report item, in report order, the words
        /// reportID, flags, reportSize, reportCount, logicalMin, logicalMax,
        /// usageMin, usageMax, usageCount, then usageCount usages. Usages are
        /// extended: (usage page << 16) | usage. Flags: see ItemFlags.
        /// forceFeedback: the browser is expected to be able to vibrate it.
        /// xinputLayout: the browser shows Windows' HID view of an XInput
        /// controller (X, Y, Rx, Ry, one shared trigger axis Z, buttons and a
        /// hat), not the controller's own HID reports. FreeStick's built-in
        /// HID mappings describe the controllers' own reports (as macOS shows
        /// them), so this layout gets its own mapping instead, the same for
        /// every such controller (both triggers on one axis:
        /// CombinedTriggersReversed). It works as soon as the page opens;
        /// once the browser's XInput gamepad is paired with it, the gamepad
        /// (separate triggers, Guide) replaces it. Native FreeStick reads
        /// these controllers through XInput on Windows too. A mapping added
        /// or removed at runtime for its vendor and product ID applies
        /// instead: it is taken to describe what this browser shows (for
        /// example one recorded from it), and the view then replaces the
        /// gamepad.
        void deviceAdded(int handle, vendorIDType vendorID, productIDType productID,
                         const char * productName, const int32_t * items, int itemWords,
                         bool forceFeedback, bool xinputLayout);

        /// FreeStick's mapping; for Windows' XInput HID layout, the layout's
        /// mapping or a runtime one (see deviceAdded).
        FSUSBElementInfoMap lookUpDeviceInputFromUSBID(vendorIDType vendorUSBID, productIDType productUSBID,
                                                       idNumber controlID, minMaxNumber min, minMaxNumber max,
                                                       physicalValueNumber value,
                                                       bool forceAnalogLookup = false) override;
        void deviceRemoved(int handle);
        /// timeStamp: the report event's time, in milliseconds on the page's
        /// performance.now() clock (0 when unknown).
        void inputReport(int handle, int reportID, const uint8_t * data, int length, double timeStamp);

        enum ItemFlags { ItemConstant = 1, ItemArray = 2, ItemRange = 4 };

    protected:
        /// Notes that the mapping of these IDs changed at runtime (see
        /// deviceAdded), then updates their controllers.
        void updateDevicesForMappingChange(vendorIDType vendorUSBID, productIDType productUSBID) override;

    private:
        struct Field
        {
            int reportID;
            uint32_t bitOffset;
            uint32_t bitSize;
            bool isSigned;
            bool seen; // first report received by the listed element
            idNumber elementID;
            minMaxNumber logicalMin;
            minMaxNumber logicalMax;
            // The last value read, listed or hidden (for buttonChange).
            bool hasLast;
            physicalValueNumber last;
        };
        struct Device
        {
            idNumber deviceID; // 0 while hidden
            vendorIDType vendorID;
            productIDType productID;
            std::string productName; // as the browser gave it
            std::string name; // product name, surrounding spaces removed
            bool forceFeedback;
            bool xinputLayout;
            bool hidden = false;
            int rumbleGamepad = 0;
            std::vector<Field> fields; // one per element, in element order
            // When a button or the hat switch last changed, and the time
            // before (emscripten_get_now(), milliseconds).
            double buttonChange = -1e9;
            double previousButtonChange = -1e9;
        };
        bool hasMapping(vendorIDType vendorID, productIDType productID) const;
        /// Whether the mapping of these IDs counts as a mapping that
        /// replaces the browser's gamepad: not the layout mapping of
        /// Windows' XInput HID view (see deviceAdded); a runtime one does.
        bool usesMapping(deviceID vendorProductID) const;
        /// Replaces the built-in mapping of the device's IDs with the
        /// mapping of Windows' XInput HID layout.
        void addXInputLayoutMapping(const Device & device);
        void describeAgain(idNumber deviceID);
        void list(int handle, Device & device);
        std::map<int, Device> _devices;
        // Vendor and product IDs (createVPId) seen with Windows' XInput HID
        // layout. On Windows every controller with such IDs has that layout.
        std::set<deviceID> _xinputLayoutIDs;
        // Vendor and product IDs (createVPId) whose mapping changed at
        // runtime (addMapping, removeMappings).
        std::set<deviceID> _runtimeMappingIDs;
        unsigned int _opened = 0;
        std::vector<uint8_t> _buffer;
    };
}
