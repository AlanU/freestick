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
// Runs the platform's device manager with FSInputSummaryExtension added, for
// the number of seconds given (10 by default).
#include "freestick.h"
#include "FSInputSummaryExtension.h"
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <thread>
#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#endif

int main(int argc, char * argv[])
{
    const int seconds = argc > 1 ? std::atoi(argv[1]) : 10;
    FreeStickDeviceManager manager;
    freestick::FSInputSummaryExtension summary(std::cout);
    manager.init();
    if (!manager.addExtension(summary))
    {
        std::cerr << "The extension was not added" << std::endl;
        return 1;
    }
    std::cout << "Listening for " << seconds << " seconds; connect a controller and press its buttons" << std::endl;
    const std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    while (std::chrono::steady_clock::now() < end)
    {
        manager.update();
#if defined(__APPLE__)
        // IOHID and GameController deliver input through the run loop.
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.01, true);
#else
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
#endif
    }
    manager.removeExtension(summary);
    return 0;
}
