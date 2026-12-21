/**************************************************************************
   Created by Alan Uthoff on 12/21/2026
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
#include <string>

namespace freestick
{
    /// Rumble through Linux evdev force feedback (FF_RUMBLE) on a
    /// controller's /dev/input/eventN node; the kernel driver (xpad,
    /// hid-playstation, hid-microsoft ...) drives the motors. Internal to the
    /// Linux backends; owner thread only.
    class FSLinuxRumble
    {
    public:
        FSLinuxRumble() {}
        ~FSLinuxRumble();
        FSLinuxRumble(const FSLinuxRumble &) = delete;
        FSLinuxRumble & operator=(const FSLinuxRumble &) = delete;

        /// Uses fd (opened read-write) when its device has FF_RUMBLE. The fd
        /// stays owned by the caller. Returns whether rumble is available.
        bool useDevice(int fd);
        /// Opens eventNode read-write for rumble only (the hidraw backend reads
        /// input elsewhere), and owns that fd. Returns whether rumble is
        /// available.
        bool openNode(const std::string & eventNode);
        bool available() const { return _fd >= 0; }
        /// Strengths 0 to 1; durationMilliseconds 1 to 65535 (longer is cut).
        bool play(float weakMotor, float strongMotor, unsigned int durationMilliseconds) const;
        void stop() const;

    private:
        void release();
        int _fd = -1;
        bool _ownsFD = false;
        mutable int _effect = -1;
    };
}
