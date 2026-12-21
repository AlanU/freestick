/**************************************************************************
   Created by Alan Uthoff on 12/20/2026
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
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace freestick
{
    class FSLinuxRumble;

    /**
     * Linux backend: HID game controllers through hidraw (/dev/hidrawN).
     *
     * Each controller's HID report descriptor is read from sysfs
     * (/sys/class/hidraw/hidrawN/device/report_descriptor), parsed by
     * FSHIDDescriptorParser and laid out by FSHIDReportDecoder, the same
     * decoding the browser (WebHID) backend uses. Element IDs are
     * (usage page << 16) | usage, so FreeStick's HID mappings apply as on
     * macOS IOHID and WebHID. Only devices whose top-level collection is a
     * Joystick, Gamepad or Multi-axis Controller are opened.
     *
     * Polled, like FreeStick's other backends: update() reads the device
     * nodes without blocking and handles hot-plug (inotify on /dev). No
     * threads or locks, and nothing is allocated per report.
     *
     * hidraw nodes belong to root by default. A controller that cannot be
     * opened is logged once with the fix (a udev rule) and counted by
     * deniedCount(); it is tried again when udev changes its permissions.
     * FSLinuxEvdevJoystickDeviceManager lists such controllers, with less
     * detail, and every controller this manager does not have open.
     *
     * Rumble: the controller's evdev node (FSLinuxRumble), when its kernel
     * driver offers force feedback.
     */
    class FSLinuxHIDJoystickDeviceManager : public FSUpdatableJoystickDeviceManager
    {
    public:
        FSLinuxHIDJoystickDeviceManager();
        /// For tests: the hidraw sysfs class folder and the device folder to
        /// use instead of /sys/class/hidraw and /dev.
        FSLinuxHIDJoystickDeviceManager(const std::string & sysClassFolder, const std::string & deviceFolder);
        virtual ~FSLinuxHIDJoystickDeviceManager();
        virtual void init();
        virtual void update();
        /// Dispatches every change; the first report already calibrated the
        /// element (see inputReport).
        void updateEvents(idNumber joystickDeviceID, FSUSBJoyStickInputElement * elementDevice,
                          physicalValueNumber elementValue) override;

        /// Game controllers found that could not be opened for lack of
        /// permission.
        unsigned int deniedCount() const { return static_cast<unsigned int>(_denied.size()); }

        /// Whether the HID device at this sysfs path (the real path of
        /// /sys/class/hidraw/hidrawN/device) is open here.
        bool hasHIDDevice(const std::string & hidPath) const;
        /// Whether the HID device at this sysfs path is a game controller
        /// that could not be opened for lack of permission.
        bool isDeniedHIDDevice(const std::string & hidPath) const;
        /// Changes whenever a controller is opened, closed or denied.
        unsigned int changeCount() const { return _changes; }

    private:
        struct Field
        {
            int reportID;
            uint32_t bitOffset;
            uint32_t bitSize;
            bool isSigned;
            bool seen; // first report received
            idNumber elementID;
            minMaxNumber logicalMin;
            minMaxNumber logicalMax;
        };
        struct Device
        {
            int fd = -1;
            idNumber deviceID = 0;
            vendorIDType vendorID = 0;
            productIDType productID = 0;
            bool usesReportIDs = false;
            std::vector<Field> fields; // one per element, in element order
            std::vector<uint8_t> report; // read buffer: the largest input report
            std::string hidPath; // real sysfs path of the HID device
            std::unique_ptr<FSLinuxRumble> rumble; // the controller's evdev node, for rumble
        };
        /// Opens hidrawN (a name in the device folder) when it is a game
        /// controller that is not open yet.
        void tryOpen(const std::string & name);
        void close(const std::string & name);
        void readWatch();
        /// Reads every waiting report; false when the device is gone.
        bool readReports(Device & device);
        void inputReport(Device & device, int reportID, const uint8_t * data, int length);

        std::string _sysFolder;
        std::string _deviceFolder;
        int _watch = -1;
        std::map<std::string, Device> _devices; // by node name (hidrawN)
        std::map<std::string, std::string> _denied; // controllers without permission (logged once): name to HID path
        unsigned int _changes = 0;
        std::vector<uint8_t> _watchBuffer;
    };
}
