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
// A shared library for testing language bindings without controllers: the C
// API (compiled in) plus hooks that connect test controllers and send their
// values. Not part of the C API and not installed.
#include "freestick_c_internal.h"
#include "FSTestSupport.h"

#include <exception>

#define FREESTICK_TEST_HOOK(type) extern "C" FREESTICK_C_EXPORT type FREESTICK_C_CALL

using namespace freestick;

namespace
{
    // One manager for the library's lifetime; contexts created with
    // freestick_test_create listen to it.
    fstest::TestManager & manager()
    {
        static fstest::TestManager * instance = NULL;
        if (instance == NULL)
        {
            instance = new fstest::TestManager();
            instance->init();
        }
        return *instance;
    }
}

/* freestick_create, around the test manager. */
FREESTICK_TEST_HOOK(freestick_status) freestick_test_create(const freestick_options * options,
                                                            freestick_context ** out_context)
{
    return freestick_c::createWithManager(options, &manager(), out_context);
}

/* Connects a controller with a button (element 0x90001, 0..1), a second
 * button (0x9000c), a Z axis (0x10032, 0..255) and an X axis (0x10030,
 * -32768..32767); identified as vendor_id and product_id. Returns its ID. */
FREESTICK_TEST_HOOK(uint32_t) freestick_test_connect(uint32_t vendor_id, uint32_t product_id)
{
    static const std::vector<fstest::ElementSpec> elements = {
        {0x00090001, 0, 1}, {0x0009000c, 0, 1}, {0x00010032, 0, 255}, {0x00010030, -32768, 32767}};
    return manager().connect(static_cast<vendorIDType>(vendor_id), static_cast<productIDType>(product_id), elements);
}

/* Sends an element value; 0 when the controller or element does not exist. */
FREESTICK_TEST_HOOK(int32_t) freestick_test_send(uint32_t device_id, uint32_t element_id, int32_t value)
{
    try
    {
        manager().send(device_id, element_id, value);
        return 1;
    }
    catch (const std::exception &)
    {
        return 0;
    }
}

FREESTICK_TEST_HOOK(void) freestick_test_disconnect(uint32_t device_id)
{
    if (manager().getDevice(device_id) != NULL)
        manager().disconnect(device_id);
}
