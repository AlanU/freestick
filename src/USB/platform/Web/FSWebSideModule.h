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

namespace freestick
{
    /// Runs the browser glue (freestick_webhid.js and freestick_gamepad.js) when
    /// FreeStick is part of an Emscripten side module, such as a game engine
    /// extension: a side module cannot carry --post-js files. The glue runs in
    /// the main module's scope and adds the same Module.freestickWebHID and
    /// Module.freestickGamepad as in a module of its own. Does nothing after the
    /// first call. Needs a main module that supports EM_ASM in side modules, as
    /// every -sMAIN_MODULE build does.
    void installWebGlue();
}
