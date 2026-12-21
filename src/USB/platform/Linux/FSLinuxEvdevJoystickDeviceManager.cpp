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
#include "USB/platform/Linux/FSLinuxEvdevJoystickDeviceManager.h"
#include "USB/platform/Linux/FSLinuxEvdevJoystick.h"
#include "USB/platform/Linux/FSLinuxHIDJoystickDeviceManager.h"
#include "USB/platform/Linux/FSLinuxRumble.h"
#include "USB/common/FSUSBJoyStickInputElement.h"
#include "../src/3rdParty/EELog/src/EELog.h"
#include <cerrno>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <fstream>
#include <limits>
#include <linux/input.h>
#include <sstream>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <unistd.h>

using namespace freestick;

namespace
{
    // At most this many reads (of 64 events each) per device per update().
    const int maxReadsPerUpdate = 16;
    const size_t eventsPerRead = 64;

    bool isEventName(const char * name) { return std::strncmp(name, "event", 5) == 0; }

    // A capability bitmap from sysfs (capabilities/key, capabilities/abs):
    // hex words, most significant first, each as wide as the kernel's long.
    struct Bits
    {
        std::vector<unsigned long> words; // least significant first
        bool has(unsigned int bit) const
        {
            const size_t wordBits = 8 * sizeof(unsigned long);
            const size_t word = bit / wordBits;
            return word < words.size() && ((words[word] >> (bit % wordBits)) & 1u);
        }
        bool any(unsigned int first, unsigned int last) const
        {
            for (unsigned int bit = first; bit <= last; ++bit)
                if (has(bit))
                    return true;
            return false;
        }
    };

    bool readBits(const std::string & path, Bits & bits)
    {
        std::ifstream file(path.c_str());
        if (!file)
            return false;
        std::string word;
        std::vector<unsigned long> words;
        while (file >> word)
            words.push_back(std::strtoul(word.c_str(), nullptr, 16));
        bits.words.assign(words.rbegin(), words.rend());
        return true;
    }

    std::string readLine(const std::string & path)
    {
        std::ifstream file(path.c_str());
        std::string line;
        std::getline(file, line);
        return line;
    }

    unsigned int readHex(const std::string & path)
    {
        return static_cast<unsigned int>(std::strtoul(readLine(path).c_str(), nullptr, 16));
    }

    std::string realPath(const std::string & path)
    {
        char * resolved = ::realpath(path.c_str(), nullptr);
        if (!resolved)
            return std::string();
        std::string result(resolved);
        std::free(resolved);
        return result;
    }

    std::string baseName(const std::string & path)
    {
        const size_t slash = path.find_last_of('/');
        return slash == std::string::npos ? path : path.substr(slash + 1);
    }

    bool startsWith(const std::string & text, const char * prefix)
    {
        return text.compare(0, std::strlen(prefix), prefix) == 0;
    }

    // What the kernel's input_id builtin calls a joystick, without tablets
    // and touchpads.
    bool isJoystick(const Bits & keys, const Bits & abs)
    {
        if (keys.has(BTN_TOUCH) || keys.has(BTN_TOOL_PEN))
            return false;
        const bool gamepadButtons = keys.any(BTN_GAMEPAD, BTN_THUMBR);
        const bool joystickButtons = keys.any(BTN_JOYSTICK, BTN_GAMEPAD - 1);
        return gamepadButtons || (joystickButtons && (abs.has(ABS_X) || abs.has(ABS_HAT0X)));
    }

    // Kernel drivers that report the kernel's gamepad layout
    // (Documentation/input/gamepad.rst), not the generic HID translation.
    bool isGamepadDriver(const std::string & driver)
    {
        return driver == "xpad" || startsWith(driver, "xone") || driver == "playstation" || driver == "sony" ||
               driver == "nintendo" || driver.find("xpadneo") != std::string::npos || driver == "steam" ||
               driver == "hid-steam";
    }

    // xpad (and xone) report the Xbox X button as BTN_X and Y as BTN_Y,
    // which are BTN_NORTH and BTN_WEST: the layout's top and left swapped.
    bool usesXboxButtonCodes(const std::string & driver)
    {
        return driver == "xpad" || startsWith(driver, "xone");
    }

    void addHat(std::unordered_map<idNumber, std::vector<FSUSBElementInfoMap>> & ranges, const Bits & abs)
    {
        const minMaxNumber low = std::numeric_limits<minMaxNumber>::min();
        const minMaxNumber high = std::numeric_limits<minMaxNumber>::max();
        if (abs.has(ABS_HAT0X))
        {
            std::vector<FSUSBElementInfoMap> & x = ranges[FSLinuxEvdevJoystick::absElementID(ABS_HAT0X)];
            x.clear();
            x.push_back(FSUSBElementInfoMap(low, -1, DPadLeft, FSInputPressed));
            x.push_back(FSUSBElementInfoMap(1, high, DPadRight, FSInputPressed));
            x.push_back(FSUSBElementInfoMap(0, 0, LastValueUp, FSInputRest));
        }
        if (abs.has(ABS_HAT0Y))
        {
            std::vector<FSUSBElementInfoMap> & y = ranges[FSLinuxEvdevJoystick::absElementID(ABS_HAT0Y)];
            y.clear();
            y.push_back(FSUSBElementInfoMap(low, -1, DPadUp, FSInputPressed));
            y.push_back(FSUSBElementInfoMap(1, high, DPadDown, FSInputPressed));
            y.push_back(FSUSBElementInfoMap(0, 0, LastValueUp, FSInputRest));
        }
    }
}

FSLinuxEvdevJoystickDeviceManager::FSLinuxEvdevJoystickDeviceManager()
    : FSLinuxEvdevJoystickDeviceManager("/sys/class/input", "/dev/input")
{
}

FSLinuxEvdevJoystickDeviceManager::FSLinuxEvdevJoystickDeviceManager(const std::string & sysClassFolder,
                                                                     const std::string & deviceFolder)
    : _sysFolder(sysClassFolder), _deviceFolder(deviceFolder)
{
}

FSLinuxEvdevJoystickDeviceManager::~FSLinuxEvdevJoystickDeviceManager()
{
    for (auto & entry : _devices)
    {
        entry.second.rumble.reset(); // removes its effect while the fd is open
        if (entry.second.fd >= 0)
            ::close(entry.second.fd);
    }
    if (_watch >= 0)
        ::close(_watch);
}

void FSLinuxEvdevJoystickDeviceManager::init()
{
    FSUSBJoystickDeviceManager::init();
    _watch = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (_watch >= 0 && inotify_add_watch(_watch, _deviceFolder.c_str(), IN_CREATE | IN_DELETE | IN_ATTRIB) < 0)
    {
        ::close(_watch);
        _watch = -1;
    }
    if (_watch < 0)
        EE_WARNING << "FreeStick evdev: cannot watch " << _deviceFolder << " (" << std::strerror(errno)
                   << "); controllers plugged in later are not seen" << std::endl;
    else
        _watchBuffer.resize(4096);
    if (_hid)
        _hidChanges = _hid->changeCount();
    scan();
}

void FSLinuxEvdevJoystickDeviceManager::scan()
{
    DIR * folder = opendir(_sysFolder.c_str());
    if (!folder)
    {
        EE_WARNING << "FreeStick evdev: cannot read " << _sysFolder << " (" << std::strerror(errno) << ")"
                   << std::endl;
        return;
    }
    std::set<std::string> names;
    while (const dirent * entry = readdir(folder))
    {
        if (isEventName(entry->d_name))
            names.insert(entry->d_name);
    }
    closedir(folder);
    for (const std::string & name : names)
        tryOpen(name);
}

void FSLinuxEvdevJoystickDeviceManager::update()
{
    readWatch();
    if (_hid && _hid->changeCount() != _hidChanges)
    {
        // The hidraw backend opened, closed or was refused a controller:
        // close the evdev view of any it now has, and look again.
        _hidChanges = _hid->changeCount();
        std::vector<std::string> taken;
        for (const auto & entry : _devices)
        {
            if (!entry.second.hidPath.empty() && _hid->hasHIDDevice(entry.second.hidPath))
                taken.push_back(entry.first);
        }
        for (const std::string & name : taken)
            close(name);
        scan();
    }
    for (auto entry = _devices.begin(); entry != _devices.end();)
    {
        if (readEvents(entry->second))
        {
            ++entry;
            continue;
        }
        const std::string name = entry->first;
        ++entry; // close() erases only this device's entry
        close(name);
    }
}

void FSLinuxEvdevJoystickDeviceManager::updateEvents(idNumber joystickDeviceID, FSUSBJoyStickInputElement * elementDevice,
                                                     physicalValueNumber elementValue)
{
    FSUSBJoystickDeviceManager::updateEvents(joystickDeviceID, elementDevice, elementValue);
}

bool FSLinuxEvdevJoystickDeviceManager::readAbsInfo(int fd, unsigned int code, FSLinuxAbsInfo & info) const
{
    input_absinfo abs;
    std::memset(&abs, 0, sizeof(abs));
    if (ioctl(fd, EVIOCGABS(code), &abs) < 0)
        return false;
    info.value = abs.value;
    info.minimum = abs.minimum;
    info.maximum = abs.maximum;
    return true;
}

void FSLinuxEvdevJoystickDeviceManager::readWatch()
{
    if (_watch < 0)
        return;
    for (;;)
    {
        const ssize_t got = ::read(_watch, _watchBuffer.data(), _watchBuffer.size());
        if (got <= 0)
            return;
        for (ssize_t offset = 0; offset + static_cast<ssize_t>(sizeof(inotify_event)) <= got;)
        {
            const inotify_event * event = reinterpret_cast<const inotify_event *>(_watchBuffer.data() + offset);
            offset += sizeof(inotify_event) + event->len;
            if (event->len == 0 || !isEventName(event->name))
                continue;
            const std::string name = event->name;
            if (event->mask & IN_DELETE)
            {
                _refused.erase(name);
                close(name);
            }
            else if (event->mask & (IN_CREATE | IN_ATTRIB))
            {
                tryOpen(name);
            }
        }
    }
}

void FSLinuxEvdevJoystickDeviceManager::tryOpen(const std::string & name)
{
    if (_devices.find(name) != _devices.end())
        return;
    const std::string sysInput = _sysFolder + "/" + name + "/device/"; // the inputN device
    Bits keys, abs;
    if (!readBits(sysInput + "capabilities/key", keys) || !readBits(sysInput + "capabilities/abs", abs) ||
        !isJoystick(keys, abs))
        return;

    // The device the input belongs to: a HID device (subsystem hid) or, for
    // xpad, a USB interface. Its driver decides the layout.
    const std::string parent = realPath(sysInput + "device");
    const bool isHID = !parent.empty() && baseName(realPath(parent + "/subsystem")) == "hid";
    const std::string driver = parent.empty() ? std::string() : baseName(realPath(parent + "/driver"));
    const std::string hidPath = isHID ? parent : std::string();
    if (_hid && isHID && _hid->hasHIDDevice(hidPath))
        return; // the hidraw backend has it
    const bool limited = _hid && isHID && _hid->isDeniedHIDDevice(hidPath);

    const vendorIDType vendorID = readHex(sysInput + "id/vendor");
    const productIDType productID = readHex(sysInput + "id/product");
    const std::string productName = readLine(sysInput + "name");

    const std::string node = _deviceFolder + "/" + name;
    int fd = ::open(node.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0 && (errno == EACCES || errno == EPERM))
        fd = ::open(node.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC); // input without rumble
    if (fd < 0)
    {
        const int error = errno;
        if (error != ENOENT && error != ENODEV && _refused.insert(name).second)
            EE_WARNING << "FreeStick evdev: cannot open " << node << " (" << productName << ": "
                       << std::strerror(error) << ")" << std::endl;
        return;
    }
    _refused.erase(name);

    std::map<unsigned int, FSLinuxAbsInfo> axes;
    for (unsigned int code = 0; code < ABS_MT_SLOT; ++code)
    {
        FSLinuxAbsInfo info;
        if (abs.has(code) && readAbsInfo(fd, code, info))
            axes[code] = info;
    }
    // The gamepad layout puts the right stick on RX/RY and the triggers on
    // Z/RZ; HID joysticks put the right stick on Z/RZ.
    const bool zIsTrigger = abs.has(ABS_RX) && abs.has(ABS_RY);

    // The mapping, before the elements are created: they look it up.
    const uint64_t vendorProductID = createVPId(vendorID, productID);
    auto known = _mappings.find(vendorProductID);
    if (known == _mappings.end())
    {
        Mapping mapping;
        bool translated = false;
        if (isHID && !isGamepadDriver(driver))
        {
            // The kernel's generic HID input layer: HID button N is the Nth
            // code from the device's first joystick, gamepad or misc button;
            // Generic Desktop X ... Wheel are ABS_X ... ABS_WHEEL; the hat is
            // ABS_HAT0X/Y. Translate FreeStick's HID mapping, if it has one.
            const unsigned int base = keys.any(BTN_JOYSTICK, BTN_GAMEPAD - 1) ? BTN_JOYSTICK
                                      : keys.any(BTN_GAMEPAD, BTN_GAMEPAD + 15) ? BTN_GAMEPAD
                                                                                 : BTN_MISC;
            auto keyFor = [&](unsigned int button) -> int {
                if (button == 0)
                    return -1;
                const unsigned int code = button <= 16 ? base + button - 1 : BTN_TRIGGER_HAPPY + button - 17;
                return keys.has(code) ? static_cast<int>(code) : -1;
            };
            const auto buttons = _usageMapToInputEvent.find(vendorProductID);
            if (buttons != _usageMapToInputEvent.end())
            {
                for (const auto & entry : buttons->second)
                {
                    const int code = getUsagePageForElement(entry.first) == 0x09
                                         ? keyFor(getUsageForElement(entry.first))
                                         : -1;
                    if (code >= 0)
                    {
                        mapping.buttons[FSLinuxEvdevJoystick::keyElementID(code)] = entry.second;
                        translated = true;
                    }
                }
            }
            const auto ranges = _usageMapToInputRangeEvent.find(vendorProductID);
            if (ranges != _usageMapToInputRangeEvent.end())
            {
                for (const auto & entry : ranges->second)
                {
                    if (entry.second.empty())
                        continue;
                    const unsigned int page = getUsagePageForElement(entry.first);
                    const unsigned int usage = getUsageForElement(entry.first);
                    int code = -1;
                    bool isKey = false;
                    if (page == 0x09)
                    {
                        code = keyFor(usage);
                        isKey = true;
                    }
                    else if (page == 0x01 && usage >= 0x30 && usage <= 0x38)
                        code = static_cast<int>(usage - 0x30); // ABS_X ... ABS_WHEEL
                    else if (page == 0x02 && usage == 0xc4)
                        code = ABS_GAS;
                    else if (page == 0x02 && usage == 0xc5)
                        code = ABS_BRAKE;
                    else if (page == 0x01 && usage == 0x39)
                    {
                        addHat(mapping.ranges, abs); // each direction its own (FS33 does not apply)
                        translated = true;
                        continue;
                    }
                    if (code < 0 || (isKey ? !keys.has(code) : !abs.has(code)))
                        continue;
                    const idNumber element = isKey ? FSLinuxEvdevJoystick::keyElementID(code)
                                                   : FSLinuxEvdevJoystick::absElementID(code);
                    mapping.ranges[element] = entry.second;
                    translated = true;
                }
            }
        }
        if (!translated)
        {
            // The kernel's gamepad layout. Buttons only for gamepad drivers and
            // non-HID devices: the generic HID layer numbers buttons in report
            // order, which says nothing about their place.
            if (keys.any(BTN_GAMEPAD, BTN_THUMBR) && (isGamepadDriver(driver) || !isHID))
            {
                const bool xbox = usesXboxButtonCodes(driver);
                const struct
                {
                    unsigned int code;
                    FSDeviceInput input;
                } buttons[] = {{BTN_SOUTH, ButtonA},
                               {BTN_EAST, ButtonB},
                               {BTN_NORTH, xbox ? ButtonX : ButtonY},
                               {BTN_WEST, xbox ? ButtonY : ButtonX},
                               {BTN_TL, LeftShoulder},
                               {BTN_TR, RightShoulder},
                               {BTN_TL2, LeftShoulder2},
                               {BTN_TR2, RightShoulder2},
                               {BTN_SELECT, ButtonSelect},
                               {BTN_START, ButtonStart},
                               {BTN_MODE, ButtonCenter},
                               {BTN_THUMBL, Axis1Button},
                               {BTN_THUMBR, Axis2Button},
                               {BTN_DPAD_UP, DPadUp},
                               {BTN_DPAD_DOWN, DPadDown},
                               {BTN_DPAD_LEFT, DPadLeft},
                               {BTN_DPAD_RIGHT, DPadRight}};
                for (const auto & button : buttons)
                {
                    if (keys.has(button.code))
                        mapping.buttons[FSLinuxEvdevJoystick::keyElementID(button.code)] = button.input;
                }
            }
            const struct
            {
                unsigned int code;
                FSDeviceInput input;
            } sticks[] = {{ABS_X, XAxis},
                          {ABS_Y, YAxis},
                          {ABS_RX, XAxis2},
                          {ABS_RY, YAxis2},
                          {ABS_Z, zIsTrigger ? Trigger1 : XAxis2},
                          {ABS_RZ, zIsTrigger ? Trigger2 : YAxis2},
                          {ABS_BRAKE, Trigger1},
                          {ABS_GAS, Trigger2}};
            for (const auto & stick : sticks)
            {
                const auto axis = axes.find(stick.code);
                if (axis == axes.end() || (!zIsTrigger && (stick.code == ABS_RX || stick.code == ABS_RY)))
                    continue;
                mapping.ranges[FSLinuxEvdevJoystick::absElementID(stick.code)].push_back(
                    FSUSBElementInfoMap(axis->second.minimum, axis->second.maximum, stick.input, FSInputChanged));
            }
            addHat(mapping.ranges, abs);
        }
        known = _mappings.insert(std::make_pair(vendorProductID, mapping)).first;
    }
    applyMapping(vendorID, productID, known->second);

    Device & device = _devices[name];
    device.fd = fd;
    device.vendorID = vendorID;
    device.productID = productID;
    device.hidPath = hidPath;
    device.events.resize(eventsPerRead);
    device.rumble.reset(new FSLinuxRumble);
    device.rumble->useDevice(fd);
    device.deviceID = getNextID();
    FSLinuxEvdevJoystick * joystick = new FSLinuxEvdevJoystick(device.deviceID, vendorID, productID, productName,
                                                               device.rumble.get(), limited, zIsTrigger);
    minMaxNumber index = 0;
    for (unsigned int code = 1; code <= KEY_MAX; ++code)
    {
        if (!keys.has(code))
            continue;
        FSUSBJoyStickInputElement element(FSLinuxEvdevJoystick::keyElementID(code), device.deviceID, 0, 1, vendorID,
                                          productID, *this, 0, index++);
        joystick->addInputElement(element);
    }
    for (const auto & axis : axes)
    {
        device.absCodes.push_back(axis.first);
        FSUSBJoyStickInputElement element(FSLinuxEvdevJoystick::absElementID(axis.first), device.deviceID,
                                          axis.second.minimum, axis.second.maximum, vendorID, productID, *this,
                                          axis.second.value, index++);
        joystick->addInputElement(element);
        // The kernel gives the current value: calibrate from it, as the
        // hidraw backend does from its first report.
        FSUSBJoyStickInputElement * added = const_cast<FSUSBJoyStickInputElement *>(
            joystick->findInputElement(FSLinuxEvdevJoystick::absElementID(axis.first)));
        if (added)
        {
            added->recalibrate(axis.second.value, added->getMinValue(), added->getMaxValue());
            added->setValue(axis.second.value);
        }
    }
    EE_DEBUG << "FreeStick evdev: " << node << " opened (" << productName << ", driver " << driver
             << (limited ? ", hidraw denied" : "") << ")" << std::endl;
    addDevice(joystick);
}

void FSLinuxEvdevJoystickDeviceManager::applyMapping(vendorIDType vendorID, productIDType productID,
                                                     const Mapping & mapping)
{
    // Written to the tables directly: addMapping would count it as a runtime
    // mapping. These tables are this backend's own.
    const deviceID vendorProductID = createVPId(vendorID, productID);
    _usageMapToInputEvent[vendorProductID] = mapping.buttons;
    _usageMapToInputRangeEvent[vendorProductID] = mapping.ranges;
}

void FSLinuxEvdevJoystickDeviceManager::updateDevicesForMappingChange(vendorIDType vendorUSBID,
                                                                      productIDType productUSBID)
{
    const auto known = _mappings.find(createVPId(vendorUSBID, productUSBID));
    if (known != _mappings.end())
        applyMapping(vendorUSBID, productUSBID, known->second);
    FSUSBDeviceManager::updateDevicesForMappingChange(vendorUSBID, productUSBID);
}

void FSLinuxEvdevJoystickDeviceManager::close(const std::string & name)
{
    auto found = _devices.find(name);
    if (found == _devices.end())
        return;
    // The joystick goes first: it uses the device's rumble.
    removeDevice(const_cast<FSBaseDevice *>(getDevice(found->second.deviceID)));
    found->second.rumble.reset();
    if (found->second.fd >= 0)
        ::close(found->second.fd);
    _devices.erase(found);
    EE_DEBUG << "FreeStick evdev: " << name << " closed" << std::endl;
}

bool FSLinuxEvdevJoystickDeviceManager::readEvents(Device & device)
{
    const size_t bytes = device.events.size() * sizeof(input_event);
    for (int reads = 0; reads < maxReadsPerUpdate; ++reads)
    {
        const ssize_t got = ::read(device.fd, device.events.data(), bytes);
        if (got < 0)
        {
            if (errno == EINTR)
                continue;
            return errno == EAGAIN || errno == EWOULDBLOCK; // ENODEV: unplugged
        }
        const size_t count = static_cast<size_t>(got) / sizeof(input_event);
        for (size_t index = 0; index < count; ++index)
        {
            const input_event & event = device.events[index];
            if (event.type == EV_SYN)
            {
                if (event.code == SYN_DROPPED)
                    device.dropped = true;
                else if (event.code == SYN_REPORT && device.dropped)
                {
                    device.dropped = false;
                    resync(device);
                }
                continue;
            }
            if (device.dropped || (event.type == EV_KEY && event.value == 2)) // 2: key repeat
                continue;
            dispatch(device, event.type, event.code, event.value);
        }
        if (static_cast<size_t>(got) < bytes)
            return true; // nothing more waiting
    }
    return true;
}

void FSLinuxEvdevJoystickDeviceManager::dispatch(Device & device, unsigned int type, unsigned int code, int32_t value)
{
    idNumber elementID;
    if (type == EV_KEY)
        elementID = FSLinuxEvdevJoystick::keyElementID(code);
    else if (type == EV_ABS)
        elementID = FSLinuxEvdevJoystick::absElementID(code);
    else
        return;
    const FSUSBJoystick * joystick = getUSBJoystickDevice(device.deviceID);
    if (!joystick)
        return;
    FSUSBJoyStickInputElement * element = const_cast<FSUSBJoyStickInputElement *>(joystick->findInputElement(elementID));
    if (element && element->getValue() != value)
        updateEvents(device.deviceID, element, value);
}

void FSLinuxEvdevJoystickDeviceManager::resync(Device & device)
{
    // Events were lost: read the axes' state again. Buttons catch up at
    // their next change.
    for (unsigned int code : device.absCodes)
    {
        FSLinuxAbsInfo info;
        if (readAbsInfo(device.fd, code, info))
            dispatch(device, EV_ABS, code, info.value);
    }
}
