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
#include "FSTestSupport.h"
#include "USB/common/FSCommunityMappings.h"
#include <cstring>

using namespace fstest;

namespace
{
    const idNumber YAxisElement = 0x00010031, ZAxisElement = 0x00010032;
    const idNumber RxAxisElement = 0x00010033, RyAxisElement = 0x00010034;
    const idNumber StartElement = 0x0001003d, SelectElement = 0x0001003e, MainMenuElement = 0x00010085;
    const idNumber AcceleratorElement = 0x000200c4, BrakeElement = 0x000200c5;
    const idNumber HomeElement = 0x000c0223;

    // IDs of the test entries below: vendor f5f5, product 0101.
#define PAD_GUID "03000000f5f5000001010000"

    const char * const MacLine = PAD_GUID "00010000,Test Pad,a:b1,b:b2,x:b0,y:b3,leftshoulder:b4,rightshoulder:b5,"
        "lefttrigger:b6,righttrigger:b7,back:b8,start:b9,dpup:h0.1,dpright:h0.2,dpdown:h0.4,dpleft:h0.8,"
        "leftx:a0,lefty:a1,rightx:a2,righty:a3,platform:Mac OS X,\n";

    void addButtons(std::vector<ElementSpec> & elements, int count)
    {
        for (int button = 1; button <= count; ++button)
            elements.push_back({static_cast<idNumber>(0x00090000 | button), 0, 1});
    }

    // A hat, two sticks and buttons: the layout MacLine describes.
    std::vector<ElementSpec> dualStick(int buttons = 10)
    {
        std::vector<ElementSpec> elements = {{HatElement, 0, 7}, {XAxisElement, 0, 255}, {YAxisElement, 0, 255},
                                             {ZAxisElement, 0, 255}, {RzAxisElement, 0, 255}, {VendorElement, 0, 255}};
        addButtons(elements, buttons);
        return elements;
    }

    // Each test uses its own list, or none: what the bundled list holds
    // changes with its revision.
    struct Pad
    {
        TestManager manager;
        EventRecorder events;
        idNumber id;
        Pad(const std::string & list, const std::vector<ElementSpec> & elements) : id(0)
        {
            manager.init();
            if (!list.empty())
                FS_CHECK(manager.loadCommunityMappings(list.data(), list.size()) == 1);
            manager.ListenForAllJoysticksForEventTypes(AllEventTypes, events);
            id = manager.connect(UnknownVendor, UnknownProduct, elements);
        }
        ~Pad() { manager.UnListenForAllJoysticksForEventTypes(AllEventTypes, events); }
        FSMappingSource source() { return manager.getMappingSource(UnknownVendor, UnknownProduct); }
        FSDeviceInput press(idNumber element)
        {
            manager.send(id, element, 1);
            const FSDeviceInput input = events.events.back().input;
            manager.send(id, element, 0);
            return input;
        }
        std::vector<FSDeviceInput> inputs(idNumber element)
        {
            std::vector<FSElementCapabilities> elements;
            FS_CHECK(manager.getElementCapabilities(id, elements));
            FS_CHECK(findElement(elements, element) != NULL);
            return findElement(elements, element)->inputs;
        }
        bool maps(idNumber element, FSDeviceInput input)
        {
            const std::vector<FSDeviceInput> mapped = inputs(element);
            return mapped.size() == 1 && mapped[0] == input;
        }
        // The button events since the last call: "+" pressed, "-" released.
        std::string changes()
        {
            std::ostringstream text;
            for (const InputRecord & record : events.events)
                if (record.kind == 'D' || record.kind == 'U')
                    text << (record.kind == 'D' ? "+" : "-")
                         << (record.input == DPadUp ? "up" : record.input == DPadDown ? "down"
                             : record.input == DPadLeft ? "left" : record.input == DPadRight ? "right" : "other") << " ";
            events.events.clear();
            return text.str();
        }
    };

    std::vector<FSCommunityMapping> parse(const std::string & text)
    {
        std::vector<FSCommunityMapping> mappings;
        FSCommunityMappings::parse(text.data(), text.size(), mappings);
        return mappings;
    }
}

FS_TEST(fallback_community_maps_a_listed_controller)
{
    Pad pad(MacLine, dualStick());
    FS_CHECK(pad.source() == FSMappingCommunity);
    FS_CHECK(pad.press(0x90001) == ButtonX);
    FS_CHECK(pad.press(0x90002) == ButtonA);
    FS_CHECK(pad.press(0x90003) == ButtonB);
    FS_CHECK(pad.press(0x90004) == ButtonY);
    FS_CHECK(pad.press(0x90005) == LeftShoulder);
    FS_CHECK(pad.press(0x90007) == LeftShoulder2);
    FS_CHECK(pad.press(0x90009) == ButtonSelect);
    FS_CHECK(pad.press(0x9000a) == ButtonStart);
    FS_CHECK(pad.maps(XAxisElement, XAxis) && pad.maps(YAxisElement, YAxis));
    FS_CHECK(pad.maps(ZAxisElement, XAxis2) && pad.maps(RzAxisElement, YAxis2));
    FS_CHECK(pad.inputs(VendorElement).empty());

    std::vector<FSElementCapabilities> elements;
    FS_CHECK(pad.manager.getElementCapabilities(pad.id, elements));
    FS_CHECK(findElement(elements, ButtonElement1)->mappingSource == FSMappingCommunity);
    FS_CHECK(findElement(elements, VendorElement)->mappingSource == FSMappingNone);
    FSDeviceCapabilities device;
    FS_CHECK(pad.manager.getDeviceCapabilities(pad.id, device) && device.mappingSource == FSMappingCommunity);
}

FS_TEST(fallback_community_hat)
{
    Pad pad(MacLine, dualStick());
    pad.changes();
    pad.manager.send(pad.id, HatElement, 0);
    FS_CHECK(pad.changes() == "+up ");
    pad.manager.send(pad.id, HatElement, 8);
    FS_CHECK(pad.changes() == "-up ");
    pad.manager.send(pad.id, HatElement, 2);
    pad.manager.send(pad.id, HatElement, 15);
    FS_CHECK(pad.changes() == "+right -right ");
    pad.manager.send(pad.id, HatElement, 4);
    pad.manager.send(pad.id, HatElement, -1);
    FS_CHECK(pad.changes() == "+down -down ");
    pad.manager.send(pad.id, HatElement, 6);
    pad.manager.send(pad.id, HatElement, 8);
    FS_CHECK(pad.changes() == "+left -left ");
}

FS_TEST(fallback_community_orders_elements_by_usage)
{
    // SDL counts a Consumer page button, D-pad buttons and Start among the
    // buttons, by usage number: Button 1, Button 2, Start (3d), D-pad (90-93), Home (223).
    const char * line = PAD_GUID "00000000,Order,a:b0,b:b1,start:b2,dpup:b3,dpdown:b4,dpright:b5,dpleft:b6,guide:b7,"
        "leftx:a0,lefty:a1,lefttrigger:a3,righttrigger:a2,platform:Mac OS X,\r\n";
    Pad pad(line, {{HomeElement, 0, 1}, {0x00010093, 0, 1}, {0x00010092, 0, 1}, {0x00010091, 0, 1}, {0x00010090, 0, 1},
                   {StartElement, 0, 1}, {ButtonElement2, 0, 1}, {ButtonElement1, 0, 1}, {BrakeElement, 0, 1023},
                   {AcceleratorElement, 0, 1023}, {YAxisElement, 0, 65535}, {XAxisElement, 0, 65535}});
    FS_CHECK(pad.source() == FSMappingCommunity);
    FS_CHECK(pad.press(ButtonElement1) == ButtonA && pad.press(ButtonElement2) == ButtonB);
    FS_CHECK(pad.press(StartElement) == ButtonStart && pad.press(HomeElement) == ButtonCenter);
    FS_CHECK(pad.press(0x00010090) == DPadUp && pad.press(0x00010091) == DPadDown);
    FS_CHECK(pad.press(0x00010092) == DPadRight && pad.press(0x00010093) == DPadLeft);
    FS_CHECK(pad.maps(BrakeElement, Trigger1) && pad.maps(AcceleratorElement, Trigger2));
}

FS_TEST(fallback_community_dpad_on_axes)
{
    const char * line = PAD_GUID "00000000,NES,a:b0,b:b1,back:b2,start:b3,dpup:-a1,dpdown:+a1,dpleft:-a0,dpright:+a0,platform:Mac OS X,\n";
    std::vector<ElementSpec> elements = {{XAxisElement, 0, 255}, {YAxisElement, 0, 255}};
    addButtons(elements, 4);
    Pad pad(line, elements);
    FS_CHECK(pad.source() == FSMappingCommunity);
    pad.manager.send(pad.id, YAxisElement, 127);
    pad.changes();
    pad.manager.send(pad.id, YAxisElement, 0);
    pad.manager.send(pad.id, YAxisElement, 127);
    pad.manager.send(pad.id, YAxisElement, 255);
    pad.manager.send(pad.id, YAxisElement, 128);
    FS_CHECK(pad.changes() == "+up -up +down -down ");
    pad.manager.send(pad.id, XAxisElement, 0);
    pad.manager.send(pad.id, XAxisElement, 127);
    pad.manager.send(pad.id, XAxisElement, 255);
    pad.manager.send(pad.id, XAxisElement, 127);
    FS_CHECK(pad.changes() == "+left -left +right -right ");
}

FS_TEST(fallback_community_one_axis_for_both_triggers)
{
    const std::string fields = "a:b0,b:b1,leftx:a0,lefty:a1,";
    std::vector<ElementSpec> elements = {{XAxisElement, 0, 255}, {YAxisElement, 0, 255}, {ZAxisElement, 0, 255}};
    addButtons(elements, 2);
    {
        Pad pad(PAD_GUID "00000000,Pad," + fields + "lefttrigger:+a2,righttrigger:-a2,platform:Mac OS X,\n", elements);
        FSMappingSource source = pad.source();
        FS_CHECK(source == FSMappingCommunity);
        FS_CHECK(pad.manager.lookUpDeviceInputFromUSBID(UnknownVendor, UnknownProduct, ZAxisElement, 0, 255, 10).getDeviceInput()
                 == CombinedTriggersReversed);
    }
    {
        Pad pad(PAD_GUID "00000000,Pad," + fields + "lefttrigger:-a2,righttrigger:+a2,platform:Mac OS X,\n", elements);
        FS_CHECK(pad.manager.lookUpDeviceInputFromUSBID(UnknownVendor, UnknownProduct, ZAxisElement, 0, 255, 10).getDeviceInput()
                 == CombinedTriggers);
    }
    {
        // One half alone does not say where the trigger rests.
        Pad pad(PAD_GUID "00000000,Pad," + fields + "righttrigger:+a2,platform:Mac OS X,\n", elements);
        FS_CHECK(pad.inputs(ZAxisElement).empty());
    }
}

FS_TEST(fallback_community_entry_for_another_controller)
{
    // Fewer buttons than the entry names: not the controller it was made for.
    Pad pad(MacLine, dualStick(6));
    FS_CHECK(pad.source() == FSMappingAutomatic);
    FS_CHECK(pad.press(ButtonElement1) == Unknown_Button);
    Pad noHat(MacLine, {{ButtonElement1, 0, 1}, {XAxisElement, 0, 255}});
    FS_CHECK(noHat.source() == FSMappingNone);
}

FS_TEST(fallback_community_merging)
{
    const std::string linuxLine = PAD_GUID "00010000,Pad,a:b0,b:b1,x:b2,y:b3,leftx:a0,lefty:a1,rightx:a2,righty:a3,platform:Linux,\n";
    const std::string windowsLine = PAD_GUID "00000000,Pad,a:b0,b:b1,x:b3,y:b2,back:b6,leftx:a0,lefty:a1,rightx:a4,righty:a3,"
        "lefttrigger:a2,righttrigger:a5,platform:Windows,\n";
    // macOS alone, when it is listed.
    std::vector<FSCommunityMapping> merged = parse(linuxLine + windowsLine + MacLine);
    FS_CHECK(merged.size() == 1 && merged[0].partial == 0);
    FS_CHECK(merged[0].controls[FSCommunityA] == 2 && merged[0].controls[FSCommunityX] == 1);
    // Otherwise Linux and Windows, without what they disagree about.
    merged = parse(linuxLine + windowsLine);
    FS_CHECK(merged.size() == 1 && merged[0].partial == 0);
    FS_CHECK(merged[0].controls[FSCommunityA] == 1 && merged[0].controls[FSCommunityBack] == 7);
    FS_CHECK(merged[0].controls[FSCommunityX] == 0 && merged[0].controls[FSCommunityY] == 0);
    FS_CHECK(merged[0].controls[FSCommunityRightX] == 0x82 && merged[0].controls[FSCommunityLeftTrigger] == 0);
    // Windows alone: no right stick or analog triggers.
    merged = parse(windowsLine);
    FS_CHECK(merged.size() == 1 && merged[0].partial == 1);
    FS_CHECK(merged[0].controls[FSCommunityLeftX] == 0x80 && merged[0].controls[FSCommunityRightX] == 0);
    FS_CHECK(merged[0].controls[FSCommunityLeftTrigger] == 0 && merged[0].controls[FSCommunityRightTrigger] == 0);
}

FS_TEST(fallback_community_skipped_entries)
{
    const std::string pad = ",Pad,a:b0,b:b1,x:b2,y:b3,leftx:a0,lefty:a1,";
    // Control: this entry is read.
    FS_CHECK(parse(PAD_GUID "00010000" + pad + "platform:Linux,").size() == 1);
    // A Linux driver that rearranges buttons, an SDL driver, a checksum, no
    // vendor ID, another bus, other platforms, a hint, not a GUID, cut short.
    FS_CHECK(parse(PAD_GUID "11810000" + pad + "platform:Linux,").empty());
    FS_CHECK(parse(PAD_GUID "00016800" + pad + "platform:Mac OS X,").empty());
    FS_CHECK(parse("0300abcdf5f500000101000000010000" + pad + "platform:Linux,").empty());
    FS_CHECK(parse("03000000000000000101000000010000" + pad + "platform:Linux,").empty());
    FS_CHECK(parse("06000000f5f500000101000000010000" + pad + "platform:Linux,").empty());
    FS_CHECK(parse(PAD_GUID "00010000" + pad + "platform:Android,").empty());
    FS_CHECK(parse(PAD_GUID "00010000" + pad).empty());
    FS_CHECK(parse(PAD_GUID "00010000" + pad + "hint:SDL_GAMECONTROLLER_USE_BUTTON_LABELS:=1,platform:Linux,").empty());
    FS_CHECK(parse("xinput" + pad + "platform:Windows,").empty());
    FS_CHECK(parse(PAD_GUID "0001").empty());
    FS_CHECK(parse("").empty() && parse("\n\n# a comment\n").empty() && parse(std::string(40, ',')).empty());
    // GameController's order (Y axes up) and several ports counted as one, on macOS.
    FS_CHECK(parse(PAD_GUID "00010000,Pad,a:b0,b:b1,x:b2,y:b3,leftx:a0,lefty:a1~,platform:Mac OS X,").empty());
    FS_CHECK(parse(PAD_GUID "00010000,Pad,a:b4,b:b2,x:b6,y:b0,leftx:a0,lefty:a2,platform:Mac OS X,").empty());
}

FS_TEST(fallback_community_unusable_fields)
{
    const std::vector<FSCommunityMapping> mappings = parse(PAD_GUID
        "00000000,Pad,a:b0,b:b0,x:b999999999999,y:q4,leftshoulder:,rightshoulder:b,back:b1x,start:h1.1,guide:h0.3,"
        "leftstick:+b2,rightstick:a3,lefttrigger:a4~,leftx:a0,rightx:a2,righty:a2,dpup:h0.1,paddle1:b7,junk,"
        "misc1:b8,platform:Mac OS X,");
    FS_CHECK(mappings.size() == 1);
    // Only the last button is left: a and b share one, the left stick and D-pad are incomplete.
    for (int control = 0; control < FSCommunityControlCount; ++control)
        FS_CHECK(mappings[0].controls[control] == (control == FSCommunityMisc1 ? 9 : 0));
}

FS_TEST(fallback_community_load_replaces_the_list)
{
    Pad pad(MacLine, dualStick());
    FS_CHECK(pad.press(ButtonElement2) == ButtonA);
    // Nothing usable: the list stays.
    FS_CHECK(pad.manager.loadCommunityMappings("nothing", 7) == 0);
    FS_CHECK(pad.manager.loadCommunityMappings(NULL, 0) == 0);
    FS_CHECK(pad.press(ButtonElement2) == ButtonA);
    // A connected controller follows a new list.
    std::string changed = MacLine;
    changed.replace(changed.find("a:b1,b:b2"), 9, "a:b2,b:b1");
    FS_CHECK(pad.manager.loadCommunityMappings(changed.data(), changed.size()) == 1);
    FS_CHECK(pad.press(ButtonElement2) == ButtonB && pad.press(0x90003) == ButtonA);
    // No longer listed: only what is clear from the controller itself.
    std::string other = MacLine;
    other.replace(other.find("f5f50000"), 4, "f4f4");
    FS_CHECK(pad.manager.loadCommunityMappings(other.data(), other.size()) == 1);
    FS_CHECK(pad.source() == FSMappingAutomatic && pad.press(ButtonElement2) == Unknown_Button);
}

FS_TEST(fallback_order)
{
    TestManager manager;
    manager.init();
    FS_CHECK(manager.loadCommunityMappings(MacLine, std::strlen(MacLine)) == 1);
    // A provider comes first.
    TestProvider provider("provider");
    provider.mapButton(ButtonElement1, ButtonB);
    manager.addMappingProvider(provider);
    manager.connect(UnknownVendor, UnknownProduct, dualStick());
    FS_CHECK(manager.getMappingSource(UnknownVendor, UnknownProduct) == FSMappingProvider);
    manager.removeMappingProvider(provider);
    // So does an application's mapping.
    TestManager application;
    application.init();
    application.loadCommunityMappings(MacLine, std::strlen(MacLine));
    application.addMapping(UnknownVendor, UnknownProduct, ButtonElement1, ButtonB);
    application.connect(UnknownVendor, UnknownProduct, dualStick());
    FS_CHECK(application.getMappingSource(UnknownVendor, UnknownProduct) == FSMappingApplication);
    // And built-in and platform mappings.
    application.connect(LogitechVendorID, LogitechGamepadF310, dualStick());
    FS_CHECK(application.getMappingSource(LogitechVendorID, LogitechGamepadF310) == FSMappingBuiltIn);
    TestManager platform;
    platform.init();
    platform.loadCommunityMappings(MacLine, std::strlen(MacLine));
    platform.connect(UnknownVendor, UnknownProduct, dualStick(), PlatformMapped);
    FS_CHECK(platform.getMappingSource(UnknownVendor, UnknownProduct) == FSMappingNone);
    platform.connect(UnknownVendor, UnknownProduct, dualStick(), UnidentifiedJoystick);
    FS_CHECK(platform.getMappingSource(UnknownVendor, UnknownProduct) == FSMappingNone);
}

FS_TEST(fallback_turned_off)
{
    Pad pad(MacLine, dualStick());
    pad.manager.setFallbackMappings(FSFallbackAutomatic);
    FS_CHECK(pad.source() == FSMappingAutomatic);
    pad.manager.setFallbackMappings(FSFallbackNone);
    FS_CHECK(pad.source() == FSMappingNone && pad.press(ButtonElement2) == Unknown_Button);
    FS_CHECK(pad.inputs(XAxisElement).empty() || pad.inputs(XAxisElement)[0] == Unknown_Axis);
    pad.manager.setFallbackMappings(FSFallbackCommunity);
    FS_CHECK(pad.source() == FSMappingCommunity && pad.press(ButtonElement2) == ButtonA);
    // An application's change stays.
    pad.manager.addMapping(UnknownVendor, UnknownProduct, ButtonElement2, ButtonStart);
    pad.manager.setFallbackMappings(FSFallbackNone);
    FS_CHECK(pad.source() == FSMappingApplication && pad.press(ButtonElement2) == ButtonStart);
}

FS_TEST(fallback_made_again_for_another_layout)
{
    TestManager manager;
    manager.init();
    manager.setFallbackMappings(FSFallbackAutomatic);
    const idNumber first = manager.connect(UnknownVendor, UnknownProduct, dualStick());
    FS_CHECK(manager.getMappingSource(UnknownVendor, UnknownProduct) == FSMappingAutomatic);
    // The same IDs, and nothing that is clear: the first one's mapping goes with it.
    manager.disconnect(first);
    const idNumber second = manager.connect(UnknownVendor, UnknownProduct, {{ButtonElement1, 0, 1}, {XAxisElement, 0, 255}});
    FS_CHECK(manager.getMappingSource(UnknownVendor, UnknownProduct) == FSMappingNone);
    manager.disconnect(second);
    // While one is connected, its mapping stays.
    manager.connect(UnknownVendor, UnknownProduct, dualStick());
    manager.connect(UnknownVendor, UnknownProduct, {{ButtonElement1, 0, 1}});
    FS_CHECK(manager.getMappingSource(UnknownVendor, UnknownProduct) == FSMappingAutomatic);
}

FS_TEST(fallback_automatic_clear_controls_only)
{
    std::vector<ElementSpec> elements = dualStick(12);
    elements.push_back({StartElement, 0, 1});
    elements.push_back({SelectElement, 0, 1});
    elements.push_back({MainMenuElement, 0, 1});
    elements.push_back({HomeElement, 0, 1});
    elements.push_back({AcceleratorElement, 0, 255});
    elements.push_back({BrakeElement, 0, 255});
    Pad pad("", elements);
    FS_CHECK(pad.source() == FSMappingAutomatic);
    FS_CHECK(pad.press(StartElement) == ButtonStart && pad.press(SelectElement) == ButtonSelect);
    FS_CHECK(pad.press(MainMenuElement) == ButtonCenter && pad.press(HomeElement) == ButtonHome);
    FS_CHECK(pad.maps(XAxisElement, XAxis) && pad.maps(YAxisElement, YAxis));
    FS_CHECK(pad.maps(BrakeElement, Trigger1) && pad.maps(AcceleratorElement, Trigger2));
    FS_CHECK(pad.inputs(HatElement).size() == 4);
    // Numbered buttons and the other axes stay physical.
    FS_CHECK(pad.press(ButtonElement1) == Unknown_Button && pad.press(0x9000c) == Unknown_Button);
    FS_CHECK(pad.inputs(ZAxisElement).empty() && pad.inputs(RzAxisElement).empty());
}

FS_TEST(fallback_automatic_hat_ranges)
{
    // Four directions, starting at 1.
    Pad four("", {{HatElement, 1, 4}});
    const physicalValueNumber values[] = {1, 0, 2, 0, 3, 5, 4, 0};
    four.changes();
    for (physicalValueNumber value : values)
        four.manager.send(four.id, HatElement, value);
    FS_CHECK(four.changes() == "+up -up +right -right +down -down +left -left ");
    // Not a hat SDL or FreeStick knows the directions of.
    Pad sixteen("", {{HatElement, 0, 15}});
    FS_CHECK(sixteen.source() == FSMappingNone);
}

FS_TEST(fallback_automatic_needs_the_dpad_elsewhere)
{
    // X and Y without a D-pad anywhere: they may be the D-pad.
    Pad nes("", {{XAxisElement, 0, 255}, {YAxisElement, 0, 255}, {ButtonElement1, 0, 1}});
    FS_CHECK(nes.source() == FSMappingNone);
    // D-pad buttons count.
    Pad pad("", {{XAxisElement, -128, 127}, {YAxisElement, -128, 127}, {0x00010090, 0, 1}, {0x00010091, 0, 1},
                 {0x00010092, 0, 1}, {0x00010093, 0, 1}});
    FS_CHECK(pad.maps(XAxisElement, XAxis) && pad.press(0x00010093) == DPadLeft);
    // A wheel: the hat, and no sticks or triggers.
    Pad wheel("", {{HatElement, 0, 7}, {XAxisElement, 0, 65535}, {YAxisElement, 0, 255}, {0x000200c8, 0, 65535},
                   {AcceleratorElement, 0, 255}, {BrakeElement, 0, 255}});
    FS_CHECK(wheel.inputs(HatElement).size() == 4 && wheel.inputs(XAxisElement).empty());
    FS_CHECK(wheel.inputs(AcceleratorElement).empty());
}

FS_TEST(fallback_bundled_list)
{
    if (FSBundledCommunityMappingCount == 0)
        return; // built without it
    // Sorted, as the lookup needs, with every entry usable.
    FS_CHECK(FSBundledCommunityMappingCount > 500);
    for (size_t index = 0; index < FSBundledCommunityMappingCount; ++index)
    {
        const FSCommunityMapping & mapping = FSBundledCommunityMappings[index];
        if (index > 0)
        {
            const FSCommunityMapping & last = FSBundledCommunityMappings[index - 1];
            FS_CHECK((static_cast<uint32_t>(last.vendorID) << 16 | last.productID) <
                     (static_cast<uint32_t>(mapping.vendorID) << 16 | mapping.productID));
        }
        // A controller with every button, axis and a hat gets a mapping.
        FSMappingRequest request;
        request.vendorID = mapping.vendorID;
        request.productID = mapping.productID;
        for (int button = 1; button <= 127; ++button)
        {
            FSElementCapabilities element;
            element.elementID = 0x00090000 | button;
            element.maximum = 1;
            request.elements.push_back(element);
        }
        for (int axis = 0; axis < 13; ++axis)
        {
            const idNumber simulation[] = {0x000200ba, 0x000200bb, 0x000200c4, 0x000200c5};
            FSElementCapabilities element;
            element.elementID = axis < 9 ? 0x00010030 + axis : simulation[axis - 9];
            element.maximum = 255;
            request.elements.push_back(element);
        }
        FSElementCapabilities hat;
        hat.elementID = HatElement;
        hat.maximum = 7;
        request.elements.push_back(hat);
        std::vector<FSMappingEntry> entries;
        const bool provided = FSCommunityMappings().provideMapping(request, entries);
        if (!provided)
            for (uint8_t control : mapping.controls)
                if (control >= 0x8d && control < 0xc0)
                    entries.resize(1); // more axes than this controller has
        FS_CHECK(!entries.empty());
    }
}

FS_TEST(fallback_composite_manager)
{
    TestCompositeManager manager;
    manager.init();
    FS_CHECK(manager.loadCommunityMappings(MacLine, std::strlen(MacLine)) == 1);
    const idNumber id = manager.backend(1).connect(UnknownVendor, UnknownProduct, dualStick());
    FSDeviceCapabilities capabilities;
    FS_CHECK(manager.getDeviceCapabilities(id, capabilities) && capabilities.mappingSource == FSMappingCommunity);
    manager.setFallbackMappings(FSFallbackNone);
    FS_CHECK(manager.getDeviceCapabilities(id, capabilities) && capabilities.mappingSource == FSMappingNone);
}
