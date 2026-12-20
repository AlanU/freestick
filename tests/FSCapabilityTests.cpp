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

FS_TEST(capabilities_of_an_unmapped_controller)
{
    TestManager manager;
    manager.init();
    manager.setFallbackMappings(FSFallbackNone);
    const idNumber id = manager.connect(UnknownVendor, UnknownProduct,
        {{ButtonElement1, 0, 1}, {XAxisElement, 0, 255}, {HatElement, 0, 7}, {VendorElement, 0, 1000}});

    FSDeviceCapabilities device;
    FS_CHECK(manager.getDeviceCapabilities(id, device));
    FS_CHECK(device.deviceID == id && device.vendorID == UnknownVendor && device.productID == UnknownProduct);
    FS_CHECK(device.vendorIDSource == FSInfoHardware && device.elementsSource == FSInfoHardware);
    FS_CHECK(device.buttonCount == 1 && device.axisCount == 1 && device.hatCount == 1 && device.triggerCount == 0);
    FS_CHECK(device.unknownCount == 1);
    // No mapping: FreeStick's unknown inputs are not listed as logical inputs.
    FS_CHECK(device.inputs.empty());
    FS_CHECK(device.mappingSource == FSMappingNone);
    // Names FreeStick does not know are reported as unknown, not "unknown".
    FS_CHECK(device.vendorName.empty() && device.vendorNameSource == FSInfoUnknown);
    FS_CHECK(device.forceFeedback == false && device.vibrationSupport == FSVibrationNone);
    FS_CHECK(device.rawValueSource == FSInfoHardware);

    std::vector<FSElementCapabilities> elements;
    FS_CHECK(manager.getElementCapabilities(id, elements));
    FS_CHECK(elements.size() == 4);
    const FSElementCapabilities * axis = findElement(elements, XAxisElement);
    FS_CHECK(axis != NULL && axis->kind == FSElementAxis && axis->kindSource == FSInfoHardware);
    FS_CHECK(axis->usagePage == 0x01 && axis->usage == 0x30 && axis->usageSource == FSInfoHardware);
    FS_CHECK(axis->minimum == 0 && axis->maximum == 255 && axis->rangeSource == FSInfoHardware);
    FS_CHECK(axis->inputs.empty() && axis->mappingSource == FSMappingNone);
    FS_CHECK(!axis->hasReportedValue);
    FS_CHECK(findElement(elements, HatElement)->kind == FSElementHat);
    const FSElementCapabilities * vendor = findElement(elements, VendorElement);
    FS_CHECK(vendor->kind == FSElementUnknown && vendor->kindSource == FSInfoUnknown);

    manager.send(id, XAxisElement, 100);
    FS_CHECK(manager.getElementCapabilities(id, elements));
    FS_CHECK(findElement(elements, XAxisElement)->hasReportedValue);
}

FS_TEST(capabilities_of_a_controller_with_a_built_in_mapping)
{
    TestManager manager;
    manager.init();
    const idNumber id = manager.connect(LogitechVendorID, LogitechGamepadF310,
        {{0x00090001, 0, 1}, {0x00090002, 0, 1}, {0x00010030, -32768, 32767}, {0x00010032, 0, 255},
         {0x00090010, 0, 1}});

    FSDeviceCapabilities device;
    FS_CHECK(manager.getDeviceCapabilities(id, device));
    FS_CHECK(device.mappingSource == FSMappingBuiltIn);
    FS_CHECK(contains(device.inputs, ButtonA) && contains(device.inputs, ButtonB));
    FS_CHECK(contains(device.inputs, XAxis) && contains(device.inputs, Trigger1));
    FS_CHECK(!contains(device.inputs, ButtonY));
    FS_CHECK(std::is_sorted(device.inputs.begin(), device.inputs.end()));
    FS_CHECK(!device.vendorName.empty() && device.vendorNameSource == FSInfoPlatform);

    std::vector<FSElementCapabilities> elements;
    FS_CHECK(manager.getElementCapabilities(id, elements));
    const FSElementCapabilities * trigger = findElement(elements, 0x00010032);
    FS_CHECK(trigger->inputs.size() == 1 && trigger->inputs[0] == Trigger1);
    FS_CHECK(trigger->mappingSource == FSMappingBuiltIn);
    // The HID usage (Generic Desktop Z) says axis; the mapping says trigger.
    // FreeStick reports what the device said.
    FS_CHECK(trigger->kind == FSElementAxis && trigger->kindSource == FSInfoHardware);
    // An element the built-in mapping does not cover.
    FS_CHECK(findElement(elements, 0x00090010)->inputs.empty());
}

FS_TEST(capabilities_of_a_platform_mapped_controller)
{
    TestManager manager;
    manager.init();
    manager.addMapping(UnknownVendor, UnknownProduct, RzAxisElement, 0, 255, Trigger2, FSInputChanged);
    const idNumber id = manager.connect(UnknownVendor, UnknownProduct, {{RzAxisElement, 0, 255}}, PlatformMapped);
    FSDeviceCapabilities device;
    FS_CHECK(manager.getDeviceCapabilities(id, device));
    FS_CHECK(device.mappingSource == FSMappingPlatform);
    std::vector<FSElementCapabilities> elements;
    FS_CHECK(manager.getElementCapabilities(id, elements));
    // The platform names its controls, so a trigger is a trigger.
    FS_CHECK(elements[0].kind == FSElementTrigger && elements[0].kindSource == FSInfoPlatform);
    FS_CHECK(elements[0].mappingSource == FSMappingPlatform);
}

FS_TEST(capabilities_unknown_for_a_backend_without_description)
{
    TestManager manager;
    manager.init();
    const idNumber id = manager.connect(UnknownVendor, UnknownProduct, {{ButtonElement1, 0, 1}}, PlainJoystick);
    FSDeviceCapabilities device;
    FS_CHECK(manager.getDeviceCapabilities(id, device));
    FS_CHECK(device.api == FSInputAPIUnknown);
    FS_CHECK(device.vendorIDSource == FSInfoUnknown && device.productIDSource == FSInfoUnknown);
    FS_CHECK(device.elementsSource == FSInfoUnknown && device.rawValueSource == FSInfoUnknown);
    FS_CHECK(device.unknownCount == 1 && device.buttonCount == 0);
    std::vector<FSElementCapabilities> elements;
    FS_CHECK(manager.getElementCapabilities(id, elements));
    FS_CHECK(elements.size() == 1 && elements[0].kind == FSElementUnknown && elements[0].usageSource == FSInfoUnknown);
    FS_CHECK(elements[0].rangeSource == FSInfoUnknown);
}

FS_TEST(capabilities_of_a_controller_not_connected)
{
    TestManager manager;
    manager.init();
    FSDeviceCapabilities device;
    std::vector<FSElementCapabilities> elements(3);
    FS_CHECK(!manager.getDeviceCapabilities(12345, device));
    FS_CHECK(!manager.getElementCapabilities(12345, elements));
    FS_CHECK(elements.empty());
    const idNumber id = manager.connect(UnknownVendor, UnknownProduct, {{ButtonElement1, 0, 1}});
    manager.disconnect(id);
    FS_CHECK(!manager.getDeviceCapabilities(id, device));
    std::vector<idNumber> ids;
    manager.getDeviceIDs(ids);
    FS_CHECK(ids.empty());
}
