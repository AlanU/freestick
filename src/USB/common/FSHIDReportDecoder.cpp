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
#include "USB/common/FSHIDReportDecoder.h"
#include <map>

using namespace freestick;

void FSHIDReportDecoder::itemsFromWords(const int32_t * words, int wordCount, std::vector<FSHIDItem> & items)
{
    items.clear();
    if (!words)
        return;
    int word = 0;
    while (word + 9 <= wordCount)
    {
        FSHIDItem item;
        item.reportID = words[word];
        item.flags = words[word + 1];
        item.reportSize = static_cast<uint32_t>(words[word + 2]);
        item.reportCount = static_cast<uint32_t>(words[word + 3]);
        item.logicalMin = words[word + 4];
        item.logicalMax = words[word + 5];
        item.usageMin = static_cast<uint32_t>(words[word + 6]);
        item.usageMax = static_cast<uint32_t>(words[word + 7]);
        const int usageCount = words[word + 8];
        const int32_t * usages = words + word + 9;
        word += 9 + (usageCount > 0 ? usageCount : 0);
        if (word > wordCount)
            break;
        for (int index = 0; index < usageCount; ++index)
            item.usages.push_back(static_cast<uint32_t>(usages[index]));
        items.push_back(item);
    }
}

void FSHIDReportDecoder::itemsToWords(const std::vector<FSHIDItem> & items, std::vector<int32_t> & words)
{
    words.clear();
    for (const FSHIDItem & item : items)
    {
        words.push_back(item.reportID);
        words.push_back(item.flags);
        words.push_back(static_cast<int32_t>(item.reportSize));
        words.push_back(static_cast<int32_t>(item.reportCount));
        words.push_back(item.logicalMin);
        words.push_back(item.logicalMax);
        words.push_back(static_cast<int32_t>(item.usageMin));
        words.push_back(static_cast<int32_t>(item.usageMax));
        words.push_back(static_cast<int32_t>(item.usages.size()));
        for (const uint32_t usage : item.usages)
            words.push_back(static_cast<int32_t>(usage));
    }
}

void FSHIDReportDecoder::layoutFields(const std::vector<FSHIDItem> & items, std::vector<FSHIDField> & fields)
{
    fields.clear();
    std::map<int, uint32_t> reportBits;
    for (const FSHIDItem & item : items)
    {
        const int usageCount = static_cast<int>(item.usages.size());
        uint32_t & bit = reportBits[item.reportID];
        for (uint32_t index = 0; index < item.reportCount; ++index)
        {
            const uint32_t offset = bit;
            bit += item.reportSize;
            // Padding and array (selector) fields only move the offset.
            if ((item.flags & (FSHIDItemConstant | FSHIDItemArray)) || item.reportSize == 0 || item.reportSize > 32)
                continue;
            uint32_t usage = 0;
            if (item.flags & FSHIDItemRange)
            {
                usage = item.usageMin + index;
                if (usage > item.usageMax)
                    usage = item.usageMax;
            }
            else if (usageCount > 0)
            {
                usage = item.usages[index < static_cast<uint32_t>(usageCount) ? index : usageCount - 1];
            }
            else
            {
                continue;
            }
            // (usage page << 16) | usage, as FSUSBJoystickDeviceManager::createIdForElement.
            const uint32_t elementID = ((usage >> 16) << 16) | (usage & 0xffff);
            bool known = false;
            for (const FSHIDField & other : fields)
                known = known || other.elementID == elementID;
            if (known)
                continue; // The first field with a usage is the element.

            FSHIDField field;
            field.reportID = item.reportID;
            field.bitOffset = offset;
            field.bitSize = item.reportSize;
            field.isSigned = item.logicalMin < 0;
            field.elementID = elementID;
            field.logicalMin = item.logicalMin;
            field.logicalMax = item.logicalMax;
            fields.push_back(field);
        }
    }
}

bool FSHIDReportDecoder::readField(const uint8_t * data, int length, uint32_t bitOffset, uint32_t bitSize, uint32_t & out)
{
    if (!data || bitSize == 0 || bitSize > 32)
        return false;
    const uint32_t first = bitOffset >> 3;
    const uint32_t last = (bitOffset + bitSize - 1) >> 3;
    if (length <= 0 || last >= static_cast<uint32_t>(length))
        return false;
    uint64_t raw = 0;
    for (uint32_t index = first; index <= last; ++index)
        raw |= static_cast<uint64_t>(data[index]) << (8 * (index - first));
    raw >>= (bitOffset & 7);
    const uint64_t mask = bitSize >= 32 ? 0xffffffffull : ((1ull << bitSize) - 1);
    out = static_cast<uint32_t>(raw & mask);
    return true;
}

int64_t FSHIDReportDecoder::fieldValue(uint32_t raw, uint32_t bitSize, bool isSigned)
{
    int64_t value = raw;
    if (isSigned && bitSize < 32 && (raw & (1u << (bitSize - 1))))
        value -= (1ll << bitSize);
    else if (isSigned && bitSize == 32)
        value = static_cast<int32_t>(raw);
    return value;
}
