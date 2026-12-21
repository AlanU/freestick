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
#include "USB/platform/Linux/FSLinuxRumble.h"
#include "../src/3rdParty/EELog/src/EELog.h"
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>

using namespace freestick;

namespace
{
    bool hasRumble(int fd)
    {
        unsigned long bits[(FF_MAX + 8 * sizeof(unsigned long)) / (8 * sizeof(unsigned long))] = {0};
        if (ioctl(fd, EVIOCGBIT(EV_FF, sizeof(bits)), bits) < 0)
            return false;
        const size_t wordBits = 8 * sizeof(unsigned long);
        return (bits[FF_RUMBLE / wordBits] >> (FF_RUMBLE % wordBits)) & 1u;
    }

    uint16_t magnitude(float value)
    {
        return static_cast<uint16_t>(std::min(1.0f, std::max(0.0f, value)) * 0xffff);
    }
}

FSLinuxRumble::~FSLinuxRumble()
{
    release();
}

void FSLinuxRumble::release()
{
    if (_fd >= 0 && _effect >= 0)
        ioctl(_fd, EVIOCRMFF, _effect);
    if (_ownsFD && _fd >= 0)
        ::close(_fd);
    _fd = -1;
    _ownsFD = false;
    _effect = -1;
}

bool FSLinuxRumble::useDevice(int fd)
{
    release();
    if (fd >= 0 && hasRumble(fd))
        _fd = fd;
    return available();
}

bool FSLinuxRumble::openNode(const std::string & eventNode)
{
    release();
    const int fd = ::open(eventNode.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0)
        return false;
    if (!hasRumble(fd))
    {
        ::close(fd);
        return false;
    }
    _fd = fd;
    _ownsFD = true;
    return true;
}

bool FSLinuxRumble::play(float weakMotor, float strongMotor, unsigned int durationMilliseconds) const
{
    if (_fd < 0 || durationMilliseconds == 0)
        return false;
    ff_effect effect;
    std::memset(&effect, 0, sizeof(effect));
    effect.type = FF_RUMBLE;
    effect.id = static_cast<int16_t>(_effect); // -1: a new effect; otherwise updated in place
    effect.u.rumble.strong_magnitude = magnitude(strongMotor);
    effect.u.rumble.weak_magnitude = magnitude(weakMotor);
    effect.replay.length = static_cast<uint16_t>(std::min(durationMilliseconds, 0xffffu));
    if (ioctl(_fd, EVIOCSFF, &effect) < 0)
    {
        EE_WARNING << "FreeStick evdev: rumble upload failed (" << std::strerror(errno) << ")" << std::endl;
        return false;
    }
    _effect = effect.id;
    input_event play;
    std::memset(&play, 0, sizeof(play));
    play.type = EV_FF;
    play.code = static_cast<uint16_t>(_effect);
    play.value = 1;
    return ::write(_fd, &play, sizeof(play)) == static_cast<ssize_t>(sizeof(play));
}

void FSLinuxRumble::stop() const
{
    if (_fd < 0 || _effect < 0)
        return;
    input_event stop;
    std::memset(&stop, 0, sizeof(stop));
    stop.type = EV_FF;
    stop.code = static_cast<uint16_t>(_effect);
    stop.value = 0;
    if (::write(_fd, &stop, sizeof(stop)) != static_cast<ssize_t>(sizeof(stop)))
        EE_WARNING << "FreeStick evdev: rumble stop failed (" << std::strerror(errno) << ")" << std::endl;
}
