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
#include "FSInputSummaryExtension.h"

using namespace fstest;

FS_TEST(example_input_summary)
{
    std::ostringstream out;
    TestManager manager;
    manager.init();
    const idNumber before = manager.connect(UnknownVendor, UnknownProduct, {{ButtonElement1, 0, 1}});
    FSInputSummaryExtension summary(out);
    FS_CHECK(manager.addExtension(summary));
    FS_CHECK(out.str().find("Controller " + std::to_string(before) + ":") != std::string::npos);

    const idNumber id = manager.connect(LogitechVendorID, LogitechGamepadF310, {{0x00090001, 0, 1}, {0x00010032, 0, 255}});
    FS_CHECK(out.str().find("mapping built in") != std::string::npos);
    manager.send(id, 0x00090001, 1);
    manager.send(id, 0x00090001, 0);
    manager.send(id, 0x00010032, 128);
    FS_CHECK(summary.getRawCount(id) == 3 && summary.getInputCount(id) == 3);
    FS_CHECK(summary.getRawCount(before) == 0);
    manager.disconnect(id);
    FS_CHECK(out.str().find("disconnected after 3 raw values and 3 inputs") != std::string::npos);
    FS_CHECK(summary.getRawCount(id) == 0);
    manager.removeExtension(summary);
    manager.send(before, ButtonElement1, 1);
    FS_CHECK(summary.getRawCount(before) == 0);
}
