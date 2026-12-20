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
#include "USB/common/FSHIDReportDecoder.h"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace freestick
{
    /// The total size of one report ID's fields, in bits (without the report
    /// ID byte).
    struct FSHIDReportInfo
    {
        int reportID = 0;
        uint32_t bitSize = 0;
    };

    /// A parsed HID report descriptor (HID 1.11, section 6.2.2).
    struct FSHIDDescriptor
    {
        std::vector<FSHIDItem> inputItems; ///< Input main items, in order (padding too)
        std::vector<FSHIDReportInfo> inputReports;
        std::vector<FSHIDReportInfo> outputReports; ///< kept for output reports (rumble)
        std::vector<FSHIDReportInfo> featureReports;
        std::vector<uint32_t> topLevelUsages; ///< extended usage of each top-level collection
        bool usesReportIDs = false;
    };

    /// Parses the raw report descriptor of a HID device, as Linux gives it
    /// (HIDIOCGRDESC or /sys/class/hidraw/hidrawN/device/report_descriptor),
    /// into the item description FSHIDReportDecoder takes. Platform
    /// independent. Never reads past the buffer.
    class FSHIDDescriptorParser
    {
    public:
        /// Returns false for a malformed descriptor (a truncated item, an
        /// unbalanced collection or push/pop, a zero report size or count, a
        /// report that is too large ...): the reason is logged and
        /// descriptor holds what was parsed before it. Unknown items and long
        /// items are skipped.
        static bool parse(const uint8_t * data, size_t length, FSHIDDescriptor & descriptor);
    };
}
