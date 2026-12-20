/**************************************************************************
Created by Alan Uthoff on 12/19/2026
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

using namespace fstest;

namespace
{
    const std::vector<ElementSpec> pad = {{ButtonElement1, 0, 1}, {ButtonElement2, 0, 1}, {XAxisElement, 0, 255}};
}

FS_TEST(provider_maps_a_controller_without_mapping)
{
    TestManager manager;
    manager.init();
    TestProvider provider("buttons");
    provider.mapButton(ButtonElement1, ButtonA);
    provider.mapRange(XAxisElement, 0, 255, XAxis);
    manager.addMappingProvider(provider);
    EventRecorder events;
    manager.ListenForAllJoysticksForEventTypes(AllEventTypes, events);

    const idNumber id = manager.connect(UnknownVendor, UnknownProduct, pad);
    FS_CHECK(provider.requests == 1);
    FS_CHECK(provider.lastRequest.vendorID == UnknownVendor && provider.lastRequest.productID == UnknownProduct);
    FS_CHECK(provider.lastRequest.elements.size() == 3);
    FS_CHECK(provider.lastRequest.device.vendorIDSource == FSInfoHardware);
    const FSElementCapabilities * button = findElement(provider.lastRequest.elements, ButtonElement1);
    FS_CHECK(button != NULL && button->kind == FSElementButton && button->usagePage == 0x09 && button->usage == 1);
    FS_CHECK(manager.getMappingSource(UnknownVendor, UnknownProduct) == FSMappingProvider);
    // The provider's mapping is in place before the connect event.
    FS_CHECK(events.events.size() == 1 && events.events[0].kind == 'c');

    manager.send(id, ButtonElement1, 1);
    FS_CHECK(events.events.back().kind == 'D' && events.events.back().input == ButtonA);
    manager.send(id, ButtonElement2, 1);
    FS_CHECK(events.events.back().kind == '?');

    std::vector<FSElementCapabilities> elements;
    FS_CHECK(manager.getElementCapabilities(id, elements));
    FS_CHECK(findElement(elements, ButtonElement1)->mappingSource == FSMappingProvider);
    FS_CHECK(contains(findElement(elements, XAxisElement)->inputs, XAxis));
    FS_CHECK(findElement(elements, ButtonElement2)->inputs.empty());

    // A second controller of the same model uses the same mapping.
    manager.connect(UnknownVendor, UnknownProduct, pad);
    FS_CHECK(provider.requests == 1);
    manager.UnListenForAllJoysticksForEventTypes(AllEventTypes, events);
    manager.removeMappingProvider(provider);
}

FS_TEST(provider_not_asked_when_freestick_has_a_mapping)
{
    TestManager manager;
    manager.init();
    TestProvider provider("unused");
    provider.mapButton(0x00090001, ButtonY);
    manager.addMappingProvider(provider);
    const idNumber id = manager.connect(LogitechVendorID, LogitechGamepadF310, {{0x00090001, 0, 1}});
    FS_CHECK(provider.requests == 0);
    FS_CHECK(manager.getMappingSource(LogitechVendorID, LogitechGamepadF310) == FSMappingBuiltIn);
    EventRecorder events;
    manager.ListenForAllJoysticksForEventTypes(AllEventTypes, events);
    manager.send(id, 0x00090001, 1);
    FS_CHECK(events.events.back().input == ButtonA);
    manager.UnListenForAllJoysticksForEventTypes(AllEventTypes, events);
    manager.removeMappingProvider(provider);
}

FS_TEST(provider_not_asked_when_the_application_has_a_mapping)
{
    TestManager manager;
    manager.init();
    TestProvider provider("unused");
    provider.mapButton(ButtonElement1, ButtonY);
    manager.addMappingProvider(provider);
    manager.addMapping(UnknownVendor, UnknownProduct, ButtonElement1, ButtonB);
    FS_CHECK(manager.getMappingSource(UnknownVendor, UnknownProduct) == FSMappingApplication);
    manager.connect(UnknownVendor, UnknownProduct, pad);
    FS_CHECK(provider.requests == 0);
    FS_CHECK(manager.getMappingSource(UnknownVendor, UnknownProduct) == FSMappingApplication);
    manager.removeMappingProvider(provider);
}

FS_TEST(provider_not_asked_for_platform_mapped_or_unidentified_controllers)
{
    TestManager manager;
    manager.init();
    TestProvider provider("unused");
    provider.mapButton(ButtonElement1, ButtonY);
    manager.addMappingProvider(provider);
    manager.connect(UnknownVendor, UnknownProduct, pad, PlatformMapped);
    manager.connect(UnknownVendor, UnknownProduct + 1, pad, UnidentifiedJoystick);
    manager.connect(UnknownVendor, UnknownProduct + 2, pad, PlainJoystick);
    FS_CHECK(provider.requests == 0);
    FS_CHECK(manager.getMappingSource(UnknownVendor, UnknownProduct + 1) == FSMappingNone);
    manager.removeMappingProvider(provider);
}

FS_TEST(provider_order_and_failures)
{
    TestManager manager;
    manager.init();
    TestProvider declines("declines", false);
    declines.mapButton(ButtonElement1, ButtonY);   // ignored: it returned false
    TestProvider empty("empty");
    TestProvider invalid("invalid");
    invalid.mapButton(ButtonElement1, LastInput);
    TestProvider badRange("bad range");
    badRange.mapRange(XAxisElement, 255, 0, XAxis);
    TestProvider answers("answers");
    answers.mapButton(ButtonElement1, ButtonX);
    TestProvider never("never");
    never.mapButton(ButtonElement1, ButtonB);
    manager.addMappingProvider(declines);
    manager.addMappingProvider(empty);
    manager.addMappingProvider(invalid);
    manager.addMappingProvider(badRange);
    manager.addMappingProvider(answers);
    manager.addMappingProvider(never);
    manager.addMappingProvider(declines);   // already added: keeps its place

    EventRecorder events;
    manager.ListenForAllJoysticksForEventTypes(AllEventTypes, events);
    const idNumber id = manager.connect(UnknownVendor, UnknownProduct, pad);
    FS_CHECK(declines.requests == 1 && empty.requests == 1 && invalid.requests == 1 && badRange.requests == 1);
    FS_CHECK(answers.requests == 1 && never.requests == 0);
    manager.send(id, ButtonElement1, 1);
    FS_CHECK(events.events.back().input == ButtonX);
    manager.UnListenForAllJoysticksForEventTypes(AllEventTypes, events);
    manager.removeMappingProvider(declines);
    manager.removeMappingProvider(empty);
    manager.removeMappingProvider(invalid);
    manager.removeMappingProvider(badRange);
    manager.removeMappingProvider(answers);
    manager.removeMappingProvider(never);
}

FS_TEST(provider_none_answers)
{
    TestManager manager;
    manager.init();
    TestProvider declines("declines", false);
    manager.addMappingProvider(declines);
    EventRecorder events;
    manager.ListenForAllJoysticksForEventTypes(AllEventTypes, events);
    const idNumber id = manager.connect(UnknownVendor, UnknownProduct, pad);
    FS_CHECK(declines.requests == 1);
    FS_CHECK(manager.getMappingSource(UnknownVendor, UnknownProduct) == FSMappingNone);
    // Unmapped, as without providers.
    manager.send(id, ButtonElement1, 1);
    FS_CHECK(events.events.back().kind == '?' && events.events.back().input == Unknown_Button);
    // Asked again for the next controller, since there is still no mapping.
    manager.connect(UnknownVendor, UnknownProduct, pad);
    FS_CHECK(declines.requests == 2);
    manager.removeMappingProvider(declines);
    manager.connect(UnknownVendor, UnknownProduct, pad);
    FS_CHECK(declines.requests == 2);
    manager.UnListenForAllJoysticksForEventTypes(AllEventTypes, events);
}

FS_TEST(provider_mapping_replaced_by_the_application)
{
    TestManager manager;
    manager.init();
    TestProvider provider("buttons");
    provider.mapButton(ButtonElement1, ButtonA);
    manager.addMappingProvider(provider);
    const idNumber id = manager.connect(UnknownVendor, UnknownProduct, pad);
    FS_CHECK(manager.getMappingSource(UnknownVendor, UnknownProduct) == FSMappingProvider);

    manager.removeMappings(UnknownVendor, UnknownProduct);
    manager.addMapping(UnknownVendor, UnknownProduct, ButtonElement1, ButtonB);
    FS_CHECK(manager.getMappingSource(UnknownVendor, UnknownProduct) == FSMappingApplication);
    EventRecorder events;
    manager.ListenForAllJoysticksForEventTypes(AllEventTypes, events);
    manager.send(id, ButtonElement1, 1);
    FS_CHECK(events.events.back().input == ButtonB);

    // With every mapping removed, the provider is asked again.
    manager.removeMappings(UnknownVendor, UnknownProduct);
    FS_CHECK(manager.getMappingSource(UnknownVendor, UnknownProduct) == FSMappingNone);
    manager.connect(UnknownVendor, UnknownProduct, pad);
    FS_CHECK(provider.requests == 2);
    manager.UnListenForAllJoysticksForEventTypes(AllEventTypes, events);
    manager.removeMappingProvider(provider);
}

FS_TEST(provider_on_composite_manager)
{
    TestCompositeManager manager;
    manager.init();
    TestProvider provider("buttons");
    provider.mapButton(ButtonElement1, ButtonA);
    manager.addMappingProvider(provider);
    manager.backend(1).connect(UnknownVendor, UnknownProduct, pad);
    FS_CHECK(provider.requests == 1);
    FS_CHECK(manager.getMappingSource(UnknownVendor, UnknownProduct) == FSMappingProvider);
    manager.removeMappingProvider(provider);
    manager.backend(0).connect(UnknownVendor, UnknownProduct + 1, pad);
    FS_CHECK(provider.requests == 1);
}
