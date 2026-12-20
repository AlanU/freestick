/**************************************************************************
   Created by Alan Uthoff on 12/16/2026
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
#include "USB/common/FSHIDDescriptorParser.h"
#include "../src/3rdParty/EELog/src/EELog.h"

using namespace freestick;

namespace
{
    const size_t maxPushDepth = 16;
    const size_t maxUsages = 4096;
    const uint32_t maxReportBits = 16384u * 8u; // as the Linux kernel's HID_MAX_BUFFER_SIZE

    struct Global
    {
        uint32_t usagePage = 0;
        int32_t logicalMin = 0;
        int32_t logicalMax = 0;
        int32_t physicalMin = 0;
        int32_t physicalMax = 0;
        int32_t unitExponent = 0;
        uint32_t unit = 0;
        uint32_t reportSize = 0;
        uint32_t reportCount = 0;
        int reportID = 0;
    };

    struct Local
    {
        std::vector<uint32_t> usages;
        bool hasMin = false;
        bool hasMax = false;
        uint32_t usageMin = 0;
        uint32_t usageMax = 0;
    };

    uint32_t unsignedData(const uint8_t * data, unsigned size)
    {
        uint32_t value = 0;
        for (unsigned index = 0; index < size; ++index)
            value |= static_cast<uint32_t>(data[index]) << (8 * index);
        return value;
    }

    // Sign-extended by the item's size.
    int32_t signedData(const uint8_t * data, unsigned size)
    {
        const uint32_t value = unsignedData(data, size);
        if (size == 1)
            return static_cast<int8_t>(value);
        if (size == 2)
            return static_cast<int16_t>(value);
        return static_cast<int32_t>(value);
    }

    // The total of a report ID's fields: adds to its entry.
    void addBits(std::vector<FSHIDReportInfo> & reports, int reportID, uint32_t bits)
    {
        for (FSHIDReportInfo & report : reports)
        {
            if (report.reportID == reportID)
            {
                report.bitSize += bits;
                return;
            }
        }
        FSHIDReportInfo report;
        report.reportID = reportID;
        report.bitSize = bits;
        reports.push_back(report);
    }

    uint32_t reportBitSize(const std::vector<FSHIDReportInfo> & reports, int reportID)
    {
        for (const FSHIDReportInfo & report : reports)
        {
            if (report.reportID == reportID)
                return report.bitSize;
        }
        return 0;
    }
}

bool FSHIDDescriptorParser::parse(const uint8_t * data, size_t length, FSHIDDescriptor & descriptor)
{
    descriptor = FSHIDDescriptor();
    if (!data || length == 0)
    {
        EE_ERROR << "HID report descriptor: empty" << std::endl;
        return false;
    }

    Global global;
    Local local;
    std::vector<Global> stack;
    size_t depth = 0; // open collections
    uint32_t topUsage = 0;
    size_t position = 0;
    while (position < length)
    {
        const size_t start = position;
        const uint8_t prefix = data[position++];
        if (prefix == 0xfe)
        {
            // Long item: bDataSize, bLongItemTag, then the data. Skipped.
            if (length - position < 2)
            {
                EE_ERROR << "HID report descriptor: truncated long item at byte " << start << std::endl;
                return false;
            }
            const size_t dataSize = data[position];
            position += 2;
            if (length - position < dataSize)
            {
                EE_ERROR << "HID report descriptor: long item runs past the end at byte " << start << std::endl;
                return false;
            }
            position += dataSize;
            continue;
        }
        const unsigned size = (prefix & 3) == 3 ? 4 : (prefix & 3);
        const unsigned type = (prefix >> 2) & 3;
        const unsigned tag = prefix >> 4;
        if (length - position < size)
        {
            EE_ERROR << "HID report descriptor: item at byte " << start << " runs past the end" << std::endl;
            return false;
        }
        const uint8_t * item = data + position;
        position += size;

        if (type == 1) // global
        {
            switch (tag)
            {
            case 0x0:
                global.usagePage = unsignedData(item, size) & 0xffff;
                break;
            case 0x1:
                global.logicalMin = signedData(item, size);
                break;
            case 0x2:
                // As the Linux kernel: a maximum is unsigned when the minimum
                // is not negative (255 written in one byte as 0xff).
                global.logicalMax = global.logicalMin < 0 ? signedData(item, size)
                                                          : static_cast<int32_t>(unsignedData(item, size));
                break;
            case 0x3:
                global.physicalMin = signedData(item, size);
                break;
            case 0x4:
                global.physicalMax = signedData(item, size);
                break;
            case 0x5:
            {
                // A signed 4-bit value.
                const int32_t nibble = static_cast<int32_t>(unsignedData(item, size) & 0xf);
                global.unitExponent = nibble > 7 ? nibble - 16 : nibble;
                break;
            }
            case 0x6:
                global.unit = unsignedData(item, size);
                break;
            case 0x7:
                global.reportSize = unsignedData(item, size);
                break;
            case 0x8:
            {
                const uint32_t id = unsignedData(item, size);
                if (id == 0 || id > 255)
                {
                    EE_ERROR << "HID report descriptor: invalid report ID " << id << " at byte " << start << std::endl;
                    return false;
                }
                global.reportID = static_cast<int>(id);
                descriptor.usesReportIDs = true;
                break;
            }
            case 0x9:
                global.reportCount = unsignedData(item, size);
                break;
            case 0xa:
                if (stack.size() >= maxPushDepth)
                {
                    EE_ERROR << "HID report descriptor: push nested too deep at byte " << start << std::endl;
                    return false;
                }
                stack.push_back(global);
                break;
            case 0xb:
                if (stack.empty())
                {
                    EE_ERROR << "HID report descriptor: pop without push at byte " << start << std::endl;
                    return false;
                }
                global = stack.back();
                stack.pop_back();
                break;
            default:
                break; // reserved
            }
        }
        else if (type == 2) // local
        {
            // A usage of one or two bytes belongs to the current usage page;
            // four bytes are extended (as the Linux kernel).
            const uint32_t value = unsignedData(item, size);
            const uint32_t extended = size == 4 ? value : (global.usagePage << 16) | (value & 0xffff);
            switch (tag)
            {
            case 0x0:
                if (local.usages.size() >= maxUsages)
                {
                    EE_ERROR << "HID report descriptor: too many usages at byte " << start << std::endl;
                    return false;
                }
                local.usages.push_back(extended);
                break;
            case 0x1:
                local.hasMin = true;
                local.usageMin = extended;
                break;
            case 0x2:
                local.hasMax = true;
                local.usageMax = extended;
                break;
            default:
                break; // designators, strings and delimiters do not matter here
            }
        }
        else if (type == 0) // main
        {
            const uint32_t value = unsignedData(item, size);
            switch (tag)
            {
            case 0xa: // Collection
                if (depth == 0)
                {
                    topUsage = local.usages.empty() ? 0 : local.usages.front();
                    descriptor.topLevelUsages.push_back(topUsage);
                }
                ++depth;
                break;
            case 0xc: // End Collection
                if (depth == 0)
                {
                    EE_ERROR << "HID report descriptor: end of collection without a collection at byte " << start
                             << std::endl;
                    return false;
                }
                --depth;
                if (depth == 0)
                    topUsage = 0;
                break;
            case 0x8: // Input
            case 0x9: // Output
            case 0xb: // Feature
            {
                if (global.reportSize == 0 || global.reportCount == 0)
                {
                    EE_ERROR << "HID report descriptor: report size or count is zero at byte " << start << std::endl;
                    return false;
                }
                if (global.reportSize > maxReportBits || global.reportCount > maxReportBits ||
                    global.reportSize * global.reportCount > maxReportBits)
                {
                    EE_ERROR << "HID report descriptor: field too large at byte " << start << std::endl;
                    return false;
                }
                const uint32_t bits = global.reportSize * global.reportCount;
                std::vector<FSHIDReportInfo> & reports = tag == 0x8 ? descriptor.inputReports
                                                       : tag == 0x9 ? descriptor.outputReports
                                                                    : descriptor.featureReports;
                if (reportBitSize(reports, global.reportID) + bits > maxReportBits)
                {
                    EE_ERROR << "HID report descriptor: report " << global.reportID << " too large at byte "
                             << start << std::endl;
                    return false;
                }
                addBits(reports, global.reportID, bits);
                if (tag != 0x8)
                    break;

                FSHIDItem input;
                input.reportID = global.reportID;
                input.mainFlags = value;
                input.flags = ((value & 1) ? FSHIDItemConstant : 0) | ((value & 2) ? 0 : FSHIDItemArray);
                input.reportSize = global.reportSize;
                input.reportCount = global.reportCount;
                input.logicalMin = global.logicalMin;
                input.logicalMax = global.logicalMax;
                input.physicalMin = global.physicalMin;
                input.physicalMax = global.physicalMax;
                input.unit = global.unit;
                input.unitExponent = global.unitExponent;
                input.topCollectionUsage = topUsage;
                input.usages = local.usages;
                if (local.hasMin && local.hasMax)
                {
                    if (local.usageMin > local.usageMax)
                    {
                        EE_ERROR << "HID report descriptor: usage minimum above maximum at byte " << start
                                 << std::endl;
                        return false;
                    }
                    if (local.usages.empty())
                    {
                        input.flags |= FSHIDItemRange;
                        input.usageMin = local.usageMin;
                        input.usageMax = local.usageMax;
                    }
                    else
                    {
                        // Both: the listed usages, then the range.
                        if (local.usageMax - local.usageMin >= maxUsages)
                        {
                            EE_ERROR << "HID report descriptor: usage range too large at byte " << start
                                     << std::endl;
                            return false;
                        }
                        for (uint32_t step = 0; step <= local.usageMax - local.usageMin; ++step)
                            input.usages.push_back(local.usageMin + step);
                    }
                }
                descriptor.inputItems.push_back(input);
                break;
            }
            default:
                break; // reserved
            }
            // Local items last for one main item.
            local = Local();
        }
        // type 3 is reserved: skipped.
    }
    if (depth != 0)
    {
        EE_ERROR << "HID report descriptor: " << depth << " collection(s) not closed" << std::endl;
        return false;
    }
    if (!stack.empty())
    {
        EE_ERROR << "HID report descriptor: push without pop" << std::endl;
        return false;
    }
    return true;
}
