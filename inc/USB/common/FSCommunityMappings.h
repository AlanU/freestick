/**************************************************************************
Created by Alan Uthoff on 12/20/2026
Copyright (C) 2026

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
#include "Interfaces/IFSMappingProvider.h"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace freestick
{
    /// The controls an entry of the community list can name.
    enum FSCommunityControl
    {
        FSCommunityA, FSCommunityB, FSCommunityX, FSCommunityY,
        FSCommunityLeftShoulder, FSCommunityRightShoulder,
        FSCommunityLeftTrigger, FSCommunityRightTrigger,
        FSCommunityBack, FSCommunityStart, FSCommunityGuide,
        FSCommunityLeftStick, FSCommunityRightStick, FSCommunityMisc1,
        FSCommunityDPadUp, FSCommunityDPadDown, FSCommunityDPadLeft, FSCommunityDPadRight,
        FSCommunityLeftX, FSCommunityLeftY, FSCommunityRightX, FSCommunityRightY,
        FSCommunityControlCount
    };

    /// One controller of the community list. Each control is one byte:
    ///   0            not given
    ///   1..127       button 0..126, counting the controller's buttons
    ///   0x80 | n     axis n (0..15), its whole range
    ///   0x90 | n     axis n, from the middle to its maximum
    ///   0xa0 | n     axis n, from the middle to its minimum
    ///   0xc0 | d     the hat switch: up 1, right 2, down 4, left 8
    struct FSCommunityMapping
    {
        uint16_t vendorID;
        uint16_t productID;
        /// 1: known only from Windows, where axes are numbered differently;
        /// the right stick and analog triggers are left out.
        uint8_t partial;
        uint8_t controls[FSCommunityControlCount];
    };

    /// Mappings from the community list of controllers, SDL_GameControllerDB
    /// (https://github.com/mdqinc/SDL_GameControllerDB), in the text format
    /// SDL uses. FreeStick reads the format itself; SDL is not used.
    ///
    /// The list numbers a controller's buttons and axes in the order of their
    /// HID usages, so an entry can be translated to FreeStick's element IDs
    /// for a controller whose elements are known. Only what can be relied on
    /// is kept:
    ///   - entries for macOS come first, since that order is exactly the
    ///     HID order; then Linux and Windows entries together;
    ///   - where entries for the same vendor and product ID disagree about a
    ///     control, the control is left out;
    ///   - entries are skipped that use another order (GameController on
    ///     macOS, Linux drivers that rearrange buttons) or that have no USB
    ///     vendor ID.
    class FSCommunityMappings
    {
    public:
        /// Reads a list. False, keeping the current list, when the text has
        /// no usable entry.
        bool load(const char * text, size_t length);
        /// The number of controllers (vendor and product IDs) in the list.
        size_t size() const;
        /// Fills entries for a controller in the list. False when it is not
        /// in the list, or when its entry names a button, axis or hat switch
        /// this controller does not have: it was made for something else.
        bool provideMapping(const FSMappingRequest & request, std::vector<FSMappingEntry> & entries) const;

        /// Reads a list into mappings, sorted by vendor and product ID.
        static void parse(const char * text, size_t length, std::vector<FSCommunityMapping> & mappings);
    private:
        const FSCommunityMapping * find(vendorIDType vendorID, productIDType productID) const;
        std::vector<FSCommunityMapping> _loaded; // empty: the bundled list
    };

    /// The list bundled with FreeStick (FSCommunityMappingData.cpp, written
    /// by tools/community-mappings). Empty on iOS, tvOS and Android, where the
    /// platform maps controllers, and when FREESTICK_NO_COMMUNITY_MAPPINGS is
    /// defined.
    extern const FSCommunityMapping FSBundledCommunityMappings[];
    extern const size_t FSBundledCommunityMappingCount;
}
