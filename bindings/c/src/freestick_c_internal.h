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
#pragma once
// Internal to the C API and its tests: not installed.
#include "freestick_c.h"
#include "Interfaces/IFSDeviceManager.h"

namespace freestick_c
{
    int32_t cInput(freestick::FSDeviceInput input);
    bool coreInput(int32_t input, freestick::FSDeviceInput & core);
    uint32_t cSource(freestick::FSInfoSource source);
    /// freestick_create with a manager the caller owns and has initialized
    /// (tests); null creates the platform's manager. anyThread skips the check
    /// for the platform's input thread, for a host that brings all input to
    /// this thread itself, as FreeStick for Godot does on Android.
    freestick_status createWithManager(const freestick_options * options, freestick::IFSDeviceManager * manager,
                                       freestick_context ** out_context, bool anyThread = false);
}
