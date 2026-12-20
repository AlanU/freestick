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
#include "USB/common/FSCommunityMappings.h"
#include "USB/common/FSAutomaticMapping.h"
#include <algorithm>
#include <cstring>
#include <string>

using namespace freestick;

namespace
{
    const uint8_t NotGiven = 0;
    const uint8_t FullAxis = 0x80, UpperAxis = 0x90, LowerAxis = 0xa0, HatSwitch = 0xc0;
    const uint8_t Disagree = 0xff; // while merging only

    bool isButton(uint8_t control) { return control >= 1 && control <= 127; }
    bool isAxis(uint8_t control) { return control >= FullAxis && control < HatSwitch; }
    uint8_t axisForm(uint8_t control) { return control & 0xf0; }
    uint8_t axisIndex(uint8_t control) { return control & 0x0f; }
    bool isHat(uint8_t control) { return (control & 0xf0) == HatSwitch; }

    const char * const controlNames[FSCommunityControlCount] = {
        "a", "b", "x", "y", "leftshoulder", "rightshoulder", "lefttrigger", "righttrigger", "back", "start", "guide",
        "leftstick", "rightstick", "misc1", "dpup", "dpdown", "dpleft", "dpright", "leftx", "lefty", "rightx", "righty"};

    enum Platform { MacOS, Linux, Windows, OtherPlatform };

    struct Entry
    {
        FSCommunityMapping mapping;
        Platform platform;
    };

    bool before(const FSCommunityMapping & left, const FSCommunityMapping & right)
    {
        return left.vendorID != right.vendorID ? left.vendorID < right.vendorID : left.productID < right.productID;
    }

    bool hexByte(const char * text, unsigned int & value)
    {
        value = 0;
        for (int index = 0; index < 2; ++index)
        {
            const char digit = text[index];
            unsigned int number;
            if (digit >= '0' && digit <= '9')
                number = digit - '0';
            else if (digit >= 'a' && digit <= 'f')
                number = digit - 'a' + 10;
            else if (digit >= 'A' && digit <= 'F')
                number = digit - 'A' + 10;
            else
                return false;
            value = value * 16 + number;
        }
        return true;
    }

    // Decimal digits only; end is moved past them.
    bool readNumber(const char *& text, const char * end, unsigned int & value)
    {
        const char * start = text;
        value = 0;
        for (; text != end && *text >= '0' && *text <= '9' && text - start < 4; ++text)
            value = value * 10 + (*text - '0');
        return text != start;
    }

    // A binding: b3, a2, +a2, -a2, h0.4. Anything else (an inverted axis,
    // a second hat switch) is not used.
    uint8_t parseBinding(const std::string & text)
    {
        const char * at = text.data();
        const char * end = at + text.size();
        uint8_t form = FullAxis;
        if (at != end && (*at == '+' || *at == '-'))
            form = *at++ == '+' ? UpperAxis : LowerAxis;
        if (at == end)
            return NotGiven;
        const char kind = *at++;
        unsigned int number = 0;
        if (!readNumber(at, end, number))
            return NotGiven;
        if (kind == 'a')
            return at == end && number < 16 ? static_cast<uint8_t>(form | number) : NotGiven;
        if (form != FullAxis)
            return NotGiven;
        if (kind == 'b')
            return at == end && number < 127 ? static_cast<uint8_t>(number + 1) : NotGiven;
        unsigned int direction = 0;
        if (kind != 'h' || number != 0 || at == end || *at++ != '.' || !readNumber(at, end, direction) || at != end)
            return NotGiven;
        return direction == 1 || direction == 2 || direction == 4 || direction == 8
            ? static_cast<uint8_t>(HatSwitch | direction) : NotGiven;
    }

    // An adapter for several controllers on one HID device: macOS entries
    // count the buttons of every port, so one controller's are 2 or 4 apart.
    bool countsSeveralPorts(const FSCommunityMapping & mapping)
    {
        int buttons = 0;
        for (uint8_t control : mapping.controls)
        {
            if (isButton(control) && (control - 1) % 2 != 0)
                return false;
            buttons += isButton(control) ? 1 : 0;
        }
        return buttons >= 4;
    }

    // One line: GUID, name, then name:value fields. False when it is not for
    // a controller this list can describe (see FSCommunityMappings).
    bool parseLine(const char * line, const char * end, Entry & entry)
    {
        if (end - line < 33 || line[32] != ',')
            return false;
        // The GUID's bytes: bus, checksum, vendor, product and version, two
        // bytes each, lowest first, with zeros after vendor and product; then
        // the SDL driver the entry is for (0: none) and its data.
        unsigned int guid[16];
        for (int index = 0; index < 16; ++index)
            if (!hexByte(line + index * 2, guid[index]))
                return false;
        const bool usbOrBluetooth = (guid[0] == 3 || guid[0] == 5) && guid[1] == 0;
        if (!usbOrBluetooth || guid[2] != 0 || guid[3] != 0 || guid[6] != 0 || guid[7] != 0 ||
            guid[10] != 0 || guid[11] != 0 || guid[14] != 0)
            return false;
        const unsigned int version = guid[12] | guid[13] << 8;
        FSCommunityMapping & mapping = entry.mapping;
        std::memset(&mapping, 0, sizeof(mapping));
        mapping.vendorID = static_cast<uint16_t>(guid[4] | guid[5] << 8);
        mapping.productID = static_cast<uint16_t>(guid[8] | guid[9] << 8);
        if (mapping.vendorID == 0)
            return false;

        entry.platform = OtherPlatform;
        bool invertedY = false;
        const char * at = std::find(line + 33, end, ','); // past the name
        while (at != end)
        {
            const char * start = ++at;
            at = std::find(start, end, ',');
            const char * colon = std::find(start, at, ':');
            if (colon == at)
                continue;
            const std::string name(start, colon), value(colon + 1, at);
            if (name == "platform")
            {
                entry.platform = value == "Mac OS X" || value == "macOS" ? MacOS
                    : value == "Linux" ? Linux : value == "Windows" ? Windows : OtherPlatform;
                continue;
            }
            // Entries for one setting or one product among several with the same IDs.
            if (name == "hint" || name == "crc")
                return false;
            if (name == "lefty" || name == "righty")
                invertedY = invertedY || (!value.empty() && value[value.size() - 1] == '~');
            for (int control = 0; control < FSCommunityControlCount; ++control)
                if (name == controlNames[control])
                    mapping.controls[control] = parseBinding(value);
        }

        switch (entry.platform)
        {
        case MacOS:
            // Inverted Y axes: GameController's order, not the HID one.
            return !invertedY && !countsSeveralPorts(mapping);
        case Linux:
            // Linux marks drivers that rearrange a controller's buttons with
            // the top bit of the version.
            return (version & 0x8000) == 0;
        case Windows:
            mapping.partial = 1;
            for (int control = 0; control < FSCommunityControlCount; ++control)
            {
                uint8_t & binding = mapping.controls[control];
                const bool dpad = control >= FSCommunityDPadUp && control <= FSCommunityDPadRight;
                const bool leftStick = control == FSCommunityLeftX || control == FSCommunityLeftY;
                if (isAxis(binding) && !((dpad || leftStick) && axisIndex(binding) < 2))
                    binding = NotGiven;
            }
            return true;
        default:
            return false;
        }
    }

    // Keeps only complete sticks and D-pads, and no control given twice.
    void clean(FSCommunityMapping & mapping)
    {
        uint8_t * controls = mapping.controls;
        bool drop[FSCommunityControlCount] = {};
        for (int control = 0; control < FSCommunityControlCount; ++control)
        {
            uint8_t & binding = controls[control];
            if (binding == Disagree)
                binding = NotGiven;
            const bool trigger = control == FSCommunityLeftTrigger || control == FSCommunityRightTrigger;
            const bool dpad = control >= FSCommunityDPadUp && control <= FSCommunityDPadRight;
            const bool stick = control >= FSCommunityLeftX;
            const bool usable = isButton(binding) ? !stick
                : isHat(binding) ? dpad
                : isAxis(binding) ? (axisForm(binding) == FullAxis ? stick || trigger : dpad || trigger) : false;
            if (!usable)
                binding = NotGiven;
        }
        for (int first = 0; first < FSCommunityControlCount; ++first)
            for (int second = 0; second < FSCommunityControlCount; ++second)
            {
                const uint8_t one = controls[first], other = controls[second];
                if (first == second || one == NotGiven)
                    continue;
                const bool sameAxis = isAxis(one) && isAxis(other) && axisIndex(one) == axisIndex(other);
                drop[first] = drop[first] || one == other ||
                              (sameAxis && (axisForm(one) == FullAxis || axisForm(other) == FullAxis));
            }
        // A trigger on half an axis only together with the other trigger on
        // the other half (one axis for both); alone, its rest is not known.
        const uint8_t left = controls[FSCommunityLeftTrigger], right = controls[FSCommunityRightTrigger];
        const bool leftHalf = isAxis(left) && axisForm(left) != FullAxis;
        const bool rightHalf = isAxis(right) && axisForm(right) != FullAxis;
        const bool combined = leftHalf && rightHalf && axisIndex(left) == axisIndex(right) &&
                              !drop[FSCommunityLeftTrigger] && !drop[FSCommunityRightTrigger];
        drop[FSCommunityLeftTrigger] = drop[FSCommunityLeftTrigger] || (leftHalf && !combined);
        drop[FSCommunityRightTrigger] = drop[FSCommunityRightTrigger] || (rightHalf && !combined);
        const int groups[][2] = {{FSCommunityDPadUp, 4}, {FSCommunityLeftX, 2}, {FSCommunityRightX, 2}};
        for (const auto & group : groups)
        {
            bool complete = true;
            for (int control = group[0]; control < group[0] + group[1]; ++control)
                complete = complete && controls[control] != NotGiven && !drop[control];
            for (int control = group[0]; control < group[0] + group[1]; ++control)
                drop[control] = !complete;
        }
        for (int control = 0; control < FSCommunityControlCount; ++control)
            if (drop[control])
                controls[control] = NotGiven;
    }

    // SDL's order of a HID controller's buttons and axes: by usage number,
    // whatever the usage page.
    bool isListedButton(idNumber elementID)
    {
        const idNumber page = elementID >> 16, usage = elementID & 0xffff;
        return page == 0x09 || page == 0x0c ||
               (page == 0x01 && ((usage >= 0x90 && usage <= 0x93) || usage == 0x3d || usage == 0x3e || usage == 0x85));
    }

    bool isListedAxis(idNumber elementID)
    {
        const idNumber page = elementID >> 16, usage = elementID & 0xffff;
        return (page == 0x01 && usage >= 0x30 && usage <= 0x38) ||
               (page == 0x02 && (usage == 0xba || usage == 0xbb || usage == 0xc4 || usage == 0xc5));
    }

    bool usageBefore(const FSElementCapabilities * left, const FSElementCapabilities * right)
    {
        const idNumber one = left->elementID & 0xffff, other = right->elementID & 0xffff;
        return one != other ? one < other : left->elementID < right->elementID;
    }

    FSMappingEntry rangeEntry(const FSElementCapabilities & element, minMaxNumber minimum, minMaxNumber maximum,
                              FSDeviceInput input, FSEventAction action)
    {
        FSMappingEntry entry;
        entry.elementID = element.elementID;
        entry.isRange = true;
        entry.minimum = minimum;
        entry.maximum = maximum;
        entry.input = input;
        entry.action = action;
        return entry;
    }
}

void FSCommunityMappings::parse(const char * text, size_t length, std::vector<FSCommunityMapping> & mappings)
{
    mappings.clear();
    std::vector<Entry> entries;
    const char * end = text + length;
    for (const char * line = text; line < end;)
    {
        const char * lineEnd = std::find(line, end, '\n');
        const char * last = lineEnd;
        while (last != line && (last[-1] == '\r' || last[-1] == ' '))
            --last;
        Entry entry;
        if (parseLine(line, last, entry))
            entries.push_back(entry);
        line = lineEnd == end ? end : lineEnd + 1;
    }
    std::stable_sort(entries.begin(), entries.end(),
                     [](const Entry & left, const Entry & right) { return before(left.mapping, right.mapping); });

    for (size_t first = 0; first < entries.size();)
    {
        size_t next = first;
        bool macOS = false;
        for (; next < entries.size() && !before(entries[first].mapping, entries[next].mapping); ++next)
            macOS = macOS || entries[next].platform == MacOS;
        FSCommunityMapping merged;
        std::memset(&merged, 0, sizeof(merged));
        merged.vendorID = entries[first].mapping.vendorID;
        merged.productID = entries[first].mapping.productID;
        merged.partial = 1;
        for (size_t index = first; index < next; ++index)
        {
            const Entry & entry = entries[index];
            if (macOS && entry.platform != MacOS)
                continue;
            merged.partial = merged.partial && entry.mapping.partial;
            for (int control = 0; control < FSCommunityControlCount; ++control)
            {
                const uint8_t given = entry.mapping.controls[control];
                uint8_t & kept = merged.controls[control];
                if (given != NotGiven)
                    kept = kept == NotGiven || kept == given ? given : Disagree;
            }
        }
        clean(merged);
        if (std::count(merged.controls, merged.controls + FSCommunityControlCount, NotGiven) != FSCommunityControlCount)
            mappings.push_back(merged);
        first = next;
    }
}

bool FSCommunityMappings::load(const char * text, size_t length)
{
    std::vector<FSCommunityMapping> mappings;
    if (text != nullptr)
        parse(text, length, mappings);
    if (mappings.empty())
        return false;
    _loaded.swap(mappings);
    return true;
}

size_t FSCommunityMappings::size() const
{
    return _loaded.empty() ? FSBundledCommunityMappingCount : _loaded.size();
}

const FSCommunityMapping * FSCommunityMappings::find(vendorIDType vendorID, productIDType productID) const
{
    if (vendorID > 0xffff || productID > 0xffff || size() == 0)
        return nullptr;
    FSCommunityMapping wanted;
    wanted.vendorID = static_cast<uint16_t>(vendorID);
    wanted.productID = static_cast<uint16_t>(productID);
    const FSCommunityMapping * first = _loaded.empty() ? FSBundledCommunityMappings : _loaded.data();
    const FSCommunityMapping * last = first + size();
    const FSCommunityMapping * found = std::lower_bound(first, last, wanted, before);
    return found != last && !before(wanted, *found) ? found : nullptr;
}

bool FSCommunityMappings::provideMapping(const FSMappingRequest & request, std::vector<FSMappingEntry> & entries) const
{
    const FSCommunityMapping * mapping = find(request.vendorID, request.productID);
    // A browser maps most controllers itself; only a full mapping is better.
    if (mapping == nullptr || (mapping->partial && request.device.api == FSInputAPIWebHID))
        return false;

    std::vector<const FSElementCapabilities *> buttons, axes;
    const FSElementCapabilities * hat = nullptr;
    for (const FSElementCapabilities & element : request.elements)
    {
        if (isListedButton(element.elementID))
            buttons.push_back(&element);
        else if (isListedAxis(element.elementID))
            axes.push_back(&element);
        else if (element.elementID == 0x00010039)
            hat = &element;
    }
    std::sort(buttons.begin(), buttons.end(), usageBefore);
    std::sort(axes.begin(), axes.end(), usageBefore);
    for (uint8_t control : mapping->controls)
    {
        if ((isButton(control) && control > buttons.size()) || (isAxis(control) && axisIndex(control) >= axes.size()) ||
            (isHat(control) && hat == nullptr))
            return false;
    }

    static const FSDeviceInput inputs[FSCommunityControlCount] = {
        ButtonA, ButtonB, ButtonX, ButtonY, LeftShoulder, RightShoulder, LeftShoulder2, RightShoulder2,
        ButtonSelect, ButtonStart, ButtonCenter, Axis1Button, Axis2Button, ButtonMisc1,
        DPadUp, DPadDown, DPadLeft, DPadRight, XAxis, YAxis, XAxis2, YAxis2};
    FSDeviceInput hatDirections[4] = {LastInput, LastInput, LastInput, LastInput}; // up, right, down, left
    for (int control = 0; control < FSCommunityControlCount; ++control)
    {
        const uint8_t binding = mapping->controls[control];
        if (isButton(binding))
        {
            const FSElementCapabilities & button = *buttons[binding - 1];
            if (button.minimum != 0 || button.maximum != 1)
                continue; // not a two-state button on this controller
            FSMappingEntry entry;
            entry.elementID = button.elementID;
            entry.input = inputs[control];
            entries.push_back(entry);
        }
        else if (isHat(binding))
        {
            for (int direction = 0; direction < 4; ++direction)
                if ((binding & 0x0f) == 1 << direction)
                    hatDirections[direction] = inputs[control];
        }
        else if (isAxis(binding) && axisForm(binding) == FullAxis)
        {
            const FSElementCapabilities & axis = *axes[axisIndex(binding)];
            const FSDeviceInput input = control == FSCommunityLeftTrigger ? Trigger1
                : control == FSCommunityRightTrigger ? Trigger2 : inputs[control];
            entries.push_back(rangeEntry(axis, axis.minimum, axis.maximum, input, FSInputChanged));
        }
    }
    if (std::find(hatDirections, hatDirections + 4, LastInput) == hatDirections + 4)
        FSAddHatMapping(*hat, hatDirections, entries);

    const uint8_t leftTrigger = mapping->controls[FSCommunityLeftTrigger];
    if (isAxis(leftTrigger) && axisForm(leftTrigger) != FullAxis)
    {
        const FSElementCapabilities & axis = *axes[axisIndex(leftTrigger)];
        entries.push_back(rangeEntry(axis, axis.minimum, axis.maximum,
                                     axisForm(leftTrigger) == LowerAxis ? CombinedTriggers : CombinedTriggersReversed,
                                     FSInputChanged));
    }

    // A D-pad reported as two axes: pressed near either end, at rest between.
    for (size_t index = 0; index < axes.size() && index < 16; ++index)
    {
        FSDeviceInput lower = LastInput, upper = LastInput;
        for (int control = FSCommunityDPadUp; control <= FSCommunityDPadRight; ++control)
        {
            const uint8_t binding = mapping->controls[control];
            if (binding == (LowerAxis | index))
                lower = inputs[control];
            else if (binding == (UpperAxis | index))
                upper = inputs[control];
        }
        const FSElementCapabilities & axis = *axes[index];
        const int64_t span = static_cast<int64_t>(axis.maximum) - axis.minimum;
        if (lower == LastInput || upper == LastInput || span < 2)
            continue;
        const minMaxNumber low = static_cast<minMaxNumber>(axis.minimum + span / 4);
        const minMaxNumber high = static_cast<minMaxNumber>(axis.maximum - span / 4);
        entries.push_back(rangeEntry(axis, axis.minimum, low, lower, FSInputPressed));
        entries.push_back(rangeEntry(axis, high, axis.maximum, upper, FSInputPressed));
        entries.push_back(rangeEntry(axis, low + 1, high - 1, LastValueUp, FSInputRest));
    }
    return !entries.empty();
}
