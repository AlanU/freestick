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
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace freestick
{
    /// Flags of an input item (the values the WebHID glue sends).
    enum FSHIDItemFlags { FSHIDItemConstant = 1, FSHIDItemArray = 2, FSHIDItemRange = 4 };

    /// One Input main item of a HID report descriptor: the same information
    /// WebHID gives for each item of an input report (see
    /// FSWebHIDJoystickDeviceManager::deviceAdded). Usages are extended:
    /// (usage page << 16) | usage.
    struct FSHIDItem
    {
        int reportID = 0;
        int flags = 0; ///< FSHIDItemFlags
        uint32_t reportSize = 0; ///< bits per field
        uint32_t reportCount = 0; ///< fields
        int32_t logicalMin = 0;
        int32_t logicalMax = 0;
        uint32_t usageMin = 0; ///< with FSHIDItemRange
        uint32_t usageMax = 0;
        std::vector<uint32_t> usages; ///< one per field (the last repeats)
        // Only the descriptor parser fills these.
        int32_t physicalMin = 0;
        int32_t physicalMax = 0;
        uint32_t unit = 0;
        int32_t unitExponent = 0;
        uint32_t mainFlags = 0; ///< the Input item's own data (bit 0 constant, 1 variable, 2 relative ...)
        uint32_t topCollectionUsage = 0; ///< extended usage of the outermost collection (0: none)
    };

    /// One decoded field of an input report: where it is and what it is.
    struct FSHIDField
    {
        int reportID = 0;
        uint32_t bitOffset = 0; ///< from the first bit after the report ID byte
        uint32_t bitSize = 0;
        bool isSigned = false;
        uint32_t elementID = 0; ///< (usage page << 16) | usage
        int32_t logicalMin = 0;
        int32_t logicalMax = 0;
    };

    /// Platform-independent decoding of HID input reports, shared by the
    /// browser (WebHID) and native backends. It only describes the layout and
    /// reads field values: mapping and normalisation stay in FreeStick's
    /// existing code. Nothing here allocates while reading a report.
    class FSHIDReportDecoder
    {
    public:
        /// Items from the WebHID glue's words: for each item, reportID, flags,
        /// reportSize, reportCount, logicalMin, logicalMax, usageMin,
        /// usageMax, usageCount, then usageCount usages. A truncated last
        /// item is dropped.
        static void itemsFromWords(const int32_t * words, int wordCount, std::vector<FSHIDItem> & items);
        /// The inverse of itemsFromWords.
        static void itemsToWords(const std::vector<FSHIDItem> & items, std::vector<int32_t> & words);

        /// The fields of the input reports, in item order. Constant and array
        /// fields, fields without a usage and fields wider than 32 bits only
        /// move the bit offset. The first field with a usage is the element:
        /// later fields with the same usage are dropped. Bit offsets start at
        /// zero for each report ID.
        static void layoutFields(const std::vector<FSHIDItem> & items, std::vector<FSHIDField> & fields);

        /// Reads bitSize (1-32) bits starting at bitOffset, least significant
        /// bit first, as HID reports are laid out. Returns false past the end.
        static bool readField(const uint8_t * data, int length, uint32_t bitOffset, uint32_t bitSize, uint32_t & out);

        /// The value of a field from its raw bits: sign-extended when the
        /// field is signed.
        static int64_t fieldValue(uint32_t raw, uint32_t bitSize, bool isSigned);
    };
}
