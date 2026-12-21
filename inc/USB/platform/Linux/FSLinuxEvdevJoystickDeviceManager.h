/**************************************************************************
   Created by Alan Uthoff on 12/21/2026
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
#include <unordered_map>
#include <vector>

struct input_event;

namespace freestick
{
    class FSLinuxHIDJoystickDeviceManager;
    class FSLinuxRumble;

    /// An absolute axis's state, as EVIOCGABS gives it.
    struct FSLinuxAbsInfo
    {
        int32_t value = 0;
        int32_t minimum = 0;
        int32_t maximum = 0;
    };

    /**
     * Linux evdev backend: game controllers through /dev/input/eventN, the
     * events of their kernel driver. It lists every joystick that the hidraw
     * backend (FSLinuxHIDJoystickDeviceManager, see setHIDManager) does not
     * have open:
     * - controllers without a HID interface, such as wired Xbox controllers
     *   (xpad), which have no hidraw node;
     * - HID controllers whose hidraw node the user cannot read (a limited
     *   view, FSLinuxEvdevJoystick::isLimitedHIDView()). systemd gives the
     *   logged-in user access to joystick evdev nodes (uaccess), so these
     *   work without a udev rule.
     *
     * Mapping (written for each controller's IDs; runtime mappings, which
     * describe HID elements, do not apply here):
     * - gamepad drivers (xpad, xone, hid-playstation, hid-nintendo ...): the
     *   kernel's gamepad layout (BTN_SOUTH ..., ABS_X/Y and RX/RY sticks,
     *   ABS_Z/RZ triggers, ABS_HAT0X/Y D-pad), with xpad's BTN_X/BTN_Y;
     * - HID controllers read by the kernel's generic HID input layer that
     *   have a FreeStick mapping: that mapping, translated to the layer's
     *   event codes (HID button N, Generic Desktop X ... Wheel, the hat as a
     *   D-pad);
     * - others: the sticks, the hat and gamepad-layout buttons they have.
     *
     * Polled like the hidraw backend: update() reads without blocking and
     * follows hot-plug (inotify on /dev/input). No threads or locks; nothing
     * is allocated per event. Rumble: evdev force feedback (FSLinuxRumble).
     */
    class FSLinuxEvdevJoystickDeviceManager : public FSUpdatableJoystickDeviceManager
    {
    public:
        FSLinuxEvdevJoystickDeviceManager();
        /// For tests: the input sysfs class folder and the device folder to
        /// use instead of /sys/class/input and /dev/input.
        FSLinuxEvdevJoystickDeviceManager(const std::string & sysClassFolder, const std::string & deviceFolder);
        virtual ~FSLinuxEvdevJoystickDeviceManager();
        /// Controllers this hidraw backend has open are not listed here.
        void setHIDManager(const FSLinuxHIDJoystickDeviceManager * hid) { _hid = hid; }
        virtual void init();
        virtual void update();
        void updateEvents(idNumber joystickDeviceID, FSUSBJoyStickInputElement * elementDevice,
                          physicalValueNumber elementValue) override;

    protected:
        /// EVIOCGABS; tests replace it (their device nodes are FIFOs).
        virtual bool readAbsInfo(int fd, unsigned int code, FSLinuxAbsInfo & info) const;
        /// Runtime mappings describe HID elements: keep this backend's own.
        void updateDevicesForMappingChange(vendorIDType vendorUSBID, productIDType productUSBID) override;

    private:
        struct Mapping
        {
            std::unordered_map<idNumber, FSDeviceInput> buttons;
            std::unordered_map<idNumber, std::vector<FSUSBElementInfoMap>> ranges;
        };
        struct Device
        {
            int fd = -1;
            idNumber deviceID = 0;
            vendorIDType vendorID = 0;
            productIDType productID = 0;
            std::string hidPath; // real sysfs path of its HID device; empty when not HID
            bool dropped = false; // SYN_DROPPED: skip events until the next SYN_REPORT, then resync
            std::vector<unsigned int> absCodes;
            std::vector<input_event> events; // read buffer
            std::unique_ptr<FSLinuxRumble> rumble;
        };
        void scan();
        void tryOpen(const std::string & name);
        void close(const std::string & name);
        void readWatch();
        /// Reads every waiting event; false when the device is gone.
        bool readEvents(Device & device);
        void dispatch(Device & device, unsigned int type, unsigned int code, int32_t value);
        void resync(Device & device);
        void applyMapping(vendorIDType vendorID, productIDType productID, const Mapping & mapping);

        std::string _sysFolder;
        std::string _deviceFolder;
        int _watch = -1;
        const FSLinuxHIDJoystickDeviceManager * _hid = nullptr;
        unsigned int _hidChanges = 0;
        std::map<std::string, Device> _devices; // by node name (eventN)
        std::set<std::string> _refused; // logged once
        std::unordered_map<uint64_t, Mapping> _mappings; // by createVPId: this backend's mapping of open controllers
        std::vector<uint8_t> _watchBuffer;
    };
}
