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
#include "USB/platform/Linux/FSLinuxHIDJoystickDeviceManager.h"
#include "USB/platform/Linux/FSLinuxHIDJoystick.h"
#include "USB/platform/Linux/FSLinuxRumble.h"
#include "USB/common/FSHIDDescriptorParser.h"
#include "USB/common/FSHIDReportDecoder.h"
#include "USB/common/FSUSBJoyStickInputElement.h"
#include "../src/3rdParty/EELog/src/EELog.h"
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <fstream>
#include <iterator>
#include <sys/inotify.h>
#include <unistd.h>

using namespace freestick;

namespace
{
    // At most this many reports are read from one device per update(), so a
    // device that sends faster than the application updates cannot stall it.
    const int maxReportsPerUpdate = 256;

    bool isHIDRawName(const char * name) { return std::strncmp(name, "hidraw", 6) == 0; }

    // Top-level collections of game controllers (Generic Desktop page):
    // Joystick, Gamepad, Multi-axis Controller.
    bool isGameController(const std::vector<uint32_t> & topLevelUsages)
    {
        for (uint32_t usage : topLevelUsages)
        {
            if (usage == 0x10004 || usage == 0x10005 || usage == 0x10008)
                return true;
        }
        return false;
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

    // The evdev node (eventN) of the HID device at sysDevice
    // (.../hidrawN/device/): its input/inputM/eventN entry. Empty when none.
    std::string eventNodeName(const std::string & sysDevice)
    {
        const std::string inputs = sysDevice + "input";
        DIR * folder = opendir(inputs.c_str());
        if (!folder)
            return std::string();
        std::string found;
        while (const dirent * input = readdir(folder))
        {
            if (std::strncmp(input->d_name, "input", 5) != 0)
                continue;
            DIR * inner = opendir((inputs + "/" + input->d_name).c_str());
            if (!inner)
                continue;
            while (const dirent * entry = readdir(inner))
            {
                if (std::strncmp(entry->d_name, "event", 5) == 0)
                {
                    found = entry->d_name;
                    break;
                }
            }
            closedir(inner);
            if (!found.empty())
                break;
        }
        closedir(folder);
        return found;
    }

    bool readFile(const std::string & path, std::vector<uint8_t> & bytes)
    {
        std::ifstream file(path.c_str(), std::ios::binary);
        if (!file)
            return false;
        bytes.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
        return true;
    }

    // HID_ID=0003:0000046D:0000C216 (bus, vendor, product in hex) and
    // HID_NAME from the HID device's uevent file.
    bool readUevent(const std::string & path, vendorIDType & vendorID, productIDType & productID,
                    std::string & name)
    {
        std::ifstream file(path.c_str());
        std::string line;
        bool ids = false;
        while (std::getline(file, line))
        {
            if (line.compare(0, 7, "HID_ID=") == 0)
            {
                unsigned int bus = 0, vendor = 0, product = 0;
                if (std::sscanf(line.c_str() + 7, "%x:%x:%x", &bus, &vendor, &product) == 3)
                {
                    vendorID = static_cast<vendorIDType>(vendor);
                    productID = static_cast<productIDType>(product);
                    ids = true;
                }
            }
            else if (line.compare(0, 9, "HID_NAME=") == 0)
            {
                name = line.substr(9);
            }
        }
        return ids;
    }
}

FSLinuxHIDJoystickDeviceManager::FSLinuxHIDJoystickDeviceManager()
    : FSLinuxHIDJoystickDeviceManager("/sys/class/hidraw", "/dev")
{
}

FSLinuxHIDJoystickDeviceManager::FSLinuxHIDJoystickDeviceManager(const std::string & sysClassFolder,
                                                                 const std::string & deviceFolder)
    : _sysFolder(sysClassFolder), _deviceFolder(deviceFolder)
{
}

FSLinuxHIDJoystickDeviceManager::~FSLinuxHIDJoystickDeviceManager()
{
    for (auto & entry : _devices)
    {
        if (entry.second.fd >= 0)
            ::close(entry.second.fd);
    }
    if (_watch >= 0)
        ::close(_watch);
}

void FSLinuxHIDJoystickDeviceManager::init()
{
    FSUSBJoystickDeviceManager::init();
    // Watch before scanning, so a controller plugged in between is not missed.
    _watch = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (_watch >= 0 && inotify_add_watch(_watch, _deviceFolder.c_str(), IN_CREATE | IN_DELETE | IN_ATTRIB) < 0)
    {
        ::close(_watch);
        _watch = -1;
    }
    if (_watch < 0)
        EE_WARNING << "FreeStick hidraw: cannot watch " << _deviceFolder << " (" << std::strerror(errno)
                   << "); controllers plugged in later are not seen" << std::endl;
    else
        _watchBuffer.resize(4096);

    DIR * folder = opendir(_sysFolder.c_str());
    if (!folder)
    {
        EE_WARNING << "FreeStick hidraw: cannot read " << _sysFolder << " (" << std::strerror(errno) << ")"
                   << std::endl;
        return;
    }
    std::set<std::string> names; // in order: hidraw0, hidraw1 ...
    while (const dirent * entry = readdir(folder))
    {
        if (isHIDRawName(entry->d_name))
            names.insert(entry->d_name);
    }
    closedir(folder);
    for (const std::string & name : names)
        tryOpen(name);
}

void FSLinuxHIDJoystickDeviceManager::update()
{
    readWatch();
    for (auto entry = _devices.begin(); entry != _devices.end();)
    {
        if (readReports(entry->second))
        {
            ++entry;
            continue;
        }
        const std::string name = entry->first;
        ++entry; // close() erases only this device's entry
        close(name);
    }
}

void FSLinuxHIDJoystickDeviceManager::updateEvents(idNumber joystickDeviceID, FSUSBJoyStickInputElement * elementDevice,
                                                   physicalValueNumber elementValue)
{
    FSUSBJoystickDeviceManager::updateEvents(joystickDeviceID, elementDevice, elementValue);
}

void FSLinuxHIDJoystickDeviceManager::readWatch()
{
    if (_watch < 0)
        return;
    for (;;)
    {
        const ssize_t got = ::read(_watch, _watchBuffer.data(), _watchBuffer.size());
        if (got <= 0)
            return; // EAGAIN: nothing waiting
        for (ssize_t offset = 0; offset + static_cast<ssize_t>(sizeof(inotify_event)) <= got;)
        {
            const inotify_event * event = reinterpret_cast<const inotify_event *>(_watchBuffer.data() + offset);
            offset += sizeof(inotify_event) + event->len;
            if (event->len == 0 || !isHIDRawName(event->name))
                continue;
            const std::string name = event->name;
            if (event->mask & IN_DELETE)
            {
                if (_denied.erase(name) != 0)
                    ++_changes;
                close(name);
            }
            else if (event->mask & (IN_CREATE | IN_ATTRIB))
            {
                // udev sets the permissions after the node appears (IN_ATTRIB).
                tryOpen(name);
            }
        }
    }
}

void FSLinuxHIDJoystickDeviceManager::tryOpen(const std::string & name)
{
    if (_devices.find(name) != _devices.end())
        return;
    const std::string sysDevice = _sysFolder + "/" + name + "/device/";
    std::vector<uint8_t> bytes;
    if (!readFile(sysDevice + "report_descriptor", bytes) || bytes.empty())
        return; // not ready yet, or gone again
    FSHIDDescriptor descriptor;
    if (!FSHIDDescriptorParser::parse(bytes.data(), bytes.size(), descriptor))
    {
        EE_WARNING << "FreeStick hidraw: " << name << " has a report descriptor FreeStick cannot read" << std::endl;
        return;
    }
    if (!isGameController(descriptor.topLevelUsages))
        return;
    vendorIDType vendorID = 0;
    productIDType productID = 0;
    std::string productName;
    if (!readUevent(sysDevice + "uevent", vendorID, productID, productName))
    {
        EE_WARNING << "FreeStick hidraw: " << name << " has no HID IDs" << std::endl;
        return;
    }

    const std::string hidPath = realPath(sysDevice);
    const std::string node = _deviceFolder + "/" + name;
    const int fd = ::open(node.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0)
    {
        const int error = errno;
        if (error == EACCES || error == EPERM)
        {
            if (_denied.insert(std::make_pair(name, hidPath)).second)
            {
                ++_changes;
                char ids[16];
                std::snprintf(ids, sizeof(ids), "%04x:%04x", static_cast<unsigned int>(vendorID & 0xffff),
                              static_cast<unsigned int>(productID & 0xffff));
                EE_WARNING << "FreeStick hidraw: no permission to read " << node << " (" << productName << ", "
                           << ids << "). Add a udev rule, for example KERNEL==\"hidraw*\", ATTRS{idVendor}==\""
                           << std::string(ids, 4) << "\", TAG+=\"uaccess\", then replug the controller"
                           << std::endl;
            }
        }
        else if (error != ENOENT && error != ENODEV)
        {
            EE_WARNING << "FreeStick hidraw: cannot open " << node << " (" << std::strerror(error) << ")"
                       << std::endl;
        }
        return;
    }
    if (_denied.erase(name) != 0)
        ++_changes;

    std::vector<FSHIDField> layout;
    FSHIDReportDecoder::layoutFields(descriptor.inputItems, layout);
    uint32_t largestReport = 0;
    for (const FSHIDReportInfo & report : descriptor.inputReports)
        largestReport = report.bitSize > largestReport ? report.bitSize : largestReport;

    Device & device = _devices[name];
    device.fd = fd;
    device.vendorID = vendorID;
    device.productID = productID;
    device.usesReportIDs = descriptor.usesReportIDs;
    device.hidPath = hidPath;
    device.rumble.reset(new FSLinuxRumble);
    const std::string eventName = eventNodeName(sysDevice);
    if (!eventName.empty())
        device.rumble->openNode(_deviceFolder + "/input/" + eventName);
    // With report IDs, hidraw puts the ID byte first.
    device.report.resize((largestReport + 7) / 8 + 1);
    device.fields.reserve(layout.size());
    for (const FSHIDField & decoded : layout)
    {
        Field field;
        field.reportID = decoded.reportID;
        field.bitOffset = decoded.bitOffset;
        field.bitSize = decoded.bitSize;
        field.isSigned = decoded.isSigned;
        field.seen = false;
        field.elementID = decoded.elementID;
        field.logicalMin = decoded.logicalMin;
        field.logicalMax = decoded.logicalMax;
        device.fields.push_back(field);
    }

    device.deviceID = getNextID();
    FSLinuxHIDJoystick * joystick =
        new FSLinuxHIDJoystick(device.deviceID, vendorID, productID, productName, device.rumble.get());
    for (size_t index = 0; index < device.fields.size(); ++index)
    {
        const Field & field = device.fields[index];
        // The resting value is not known until the first report, which
        // calibrates the element (see inputReport).
        const minMaxNumber initial = field.logicalMin < 0 ? 0 : field.logicalMin;
        FSUSBJoyStickInputElement element(field.elementID, device.deviceID, field.logicalMin, field.logicalMax,
                                          vendorID, productID, *this, initial, static_cast<minMaxNumber>(index));
        joystick->addInputElement(element);
    }
    EE_DEBUG << "FreeStick hidraw: " << node << " opened: vendor " << vendorID << " product " << productID
             << " with " << device.fields.size() << " input fields" << std::endl;
    ++_changes;
    addDevice(joystick);
}

void FSLinuxHIDJoystickDeviceManager::close(const std::string & name)
{
    auto found = _devices.find(name);
    if (found == _devices.end())
        return;
    // The joystick goes first: it uses the device's rumble.
    removeDevice(const_cast<FSBaseDevice *>(getDevice(found->second.deviceID)));
    if (found->second.fd >= 0)
        ::close(found->second.fd);
    _devices.erase(found);
    ++_changes;
    EE_DEBUG << "FreeStick hidraw: " << name << " closed" << std::endl;
}

bool FSLinuxHIDJoystickDeviceManager::hasHIDDevice(const std::string & hidPath) const
{
    for (const auto & entry : _devices)
    {
        if (entry.second.hidPath == hidPath)
            return true;
    }
    return false;
}

bool FSLinuxHIDJoystickDeviceManager::isDeniedHIDDevice(const std::string & hidPath) const
{
    for (const auto & entry : _denied)
    {
        if (entry.second == hidPath)
            return true;
    }
    return false;
}

bool FSLinuxHIDJoystickDeviceManager::readReports(Device & device)
{
    uint8_t * buffer = device.report.data();
    const size_t size = device.report.size();
    for (int count = 0; count < maxReportsPerUpdate; ++count)
    {
        const ssize_t got = ::read(device.fd, buffer, size);
        if (got < 0)
        {
            if (errno == EINTR)
                continue;
            // Unplugged: ENODEV (or EIO) until the node is deleted.
            return errno == EAGAIN || errno == EWOULDBLOCK;
        }
        if (got == 0)
            return true;
        if (device.usesReportIDs)
            inputReport(device, buffer[0], buffer + 1, static_cast<int>(got) - 1);
        else
            inputReport(device, 0, buffer, static_cast<int>(got));
    }
    return true;
}

void FSLinuxHIDJoystickDeviceManager::inputReport(Device & device, int reportID, const uint8_t * data, int length)
{
    const FSUSBJoystick * joystick = getUSBJoystickDevice(device.deviceID);
    if (!joystick)
        return;
    for (Field & field : device.fields)
    {
        if (field.reportID != reportID)
            continue;
        uint32_t raw = 0;
        if (!FSHIDReportDecoder::readField(data, length, field.bitOffset, field.bitSize, raw))
            continue;
        const physicalValueNumber current =
            static_cast<physicalValueNumber>(FSHIDReportDecoder::fieldValue(raw, field.bitSize, field.isSigned));
        FSUSBJoyStickInputElement * element =
            const_cast<FSUSBJoyStickInputElement *>(joystick->findInputElement(field.elementID));
        if (!element)
            continue;
        if (!field.seen)
        {
            // The first report gives the resting value: calibrate from it and
            // store it without an event, as the macOS and WebHID backends'
            // elements start quietly. A button already pressed is still
            // reported.
            field.seen = true;
            element->recalibrate(current, element->getMinValue(), element->getMaxValue());
            const bool pressedButton = element->getMinValue() == 0 && element->getMaxValue() == 1 && current != 0;
            if (!pressedButton)
            {
                element->setValue(current);
                continue;
            }
        }
        if (element->getValue() != current)
            updateEvents(device.deviceID, element, current);
    }
}
