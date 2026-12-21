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
#include "FSWebSideModule.h"
#include "FSWebGlue.h" // Written by the CMake build from the two .js files.
#include <cstdint>
#include <emscripten.h>

extern "C"
{
    uint8_t * freestick_webhid_buffer(int size);
    int freestick_webhid_device_added(int handle, int vendorID, int productID, const char * productName,
                                      const int32_t * items, int itemWords, int forceFeedback, int xinputLayout);
    int freestick_webhid_device_removed(int handle);
    int freestick_webhid_input_report(int handle, int reportID, const uint8_t * data, int length, double timeStamp);
    uint8_t * freestick_gamepad_buffer(int size);
    int freestick_gamepad_connected(int handle, int identified, int vendorID, int productID, const char * name,
                                    int standardMapping, int buttonCount, int axisCount, int forceFeedback,
                                    int xinput);
    int freestick_gamepad_disconnected(int handle);
    int freestick_gamepad_state(int handle, const float * values, int buttonCount, int axisCount, double timestamp);
}

void freestick::installWebGlue()
{
    // The glue calls the backend by name. A side module's functions are not in
    // the main module's scope, so each name becomes a variable holding the
    // function, taken from the shared table by its pointer. The eval is a
    // direct one on purpose: the glue sees HEAPU8 and the other views of the
    // main module, which are replaced when the memory grows.
    EM_ASM({
        if (Module['freestickWebHID']) return;
        var _freestick_webhid_buffer = wasmTable.get($1);
        var _freestick_webhid_device_added = wasmTable.get($2);
        var _freestick_webhid_device_removed = wasmTable.get($3);
        var _freestick_webhid_input_report = wasmTable.get($4);
        var _freestick_gamepad_buffer = wasmTable.get($5);
        var _freestick_gamepad_connected = wasmTable.get($6);
        var _freestick_gamepad_disconnected = wasmTable.get($7);
        var _freestick_gamepad_state = wasmTable.get($8);
        eval(UTF8ToString($0));
    }, webGlue, &freestick_webhid_buffer, &freestick_webhid_device_added, &freestick_webhid_device_removed,
       &freestick_webhid_input_report, &freestick_gamepad_buffer, &freestick_gamepad_connected,
       &freestick_gamepad_disconnected, &freestick_gamepad_state);
}
