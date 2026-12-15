/**************************************************************************
Created by Alan Uthoff on 12/15/2026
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
#include <cstdint>

namespace freestick
{
    /// How a backend obtained the source time of an input event.
    enum FSTimestampSource : uint8_t
    {
        FSTimestampUnavailable = 0, ///< The backend reports no source time.
        FSTimestampOSEvent = 1,     ///< When the operating system or browser received the input.
        FSTimestampPolledSample = 2 ///< When the platform sampled a polled input state.
    };

    /// The clock a source time comes from. Only times from the same clock
    /// can be compared, and none of them is wall-clock time.
    enum FSClockDomain : uint8_t
    {
        FSClockUnknown = 0,
        FSClockAppleMachAbsolute = 1,   ///< mach_absolute_time; stops while the system sleeps.
        FSClockAppleGameController = 2, ///< GameController's lastEventTimestamp.
        FSClockAndroidMonotonic = 3,    ///< CLOCK_MONOTONIC (SystemClock.uptimeMillis); stops in deep sleep.
        FSClockBrowserPerformance = 4   ///< The page's performance.now() clock.
    };

    /// When the platform received an input, in nanoseconds on its clock.
    struct FSTimestamp
    {
        int64_t nanoseconds = 0;
        uint32_t resolutionNanoseconds = 0; ///< Smallest step of the clock; 0 when not known.
        FSTimestampSource source = FSTimestampUnavailable;
        FSClockDomain domain = FSClockUnknown;
        bool isAvailable() const {return source != FSTimestampUnavailable;}
    };
}
