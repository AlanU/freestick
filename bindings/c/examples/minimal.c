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
/* Lists controllers as they connect and prints their button presses, for the
 * number of seconds given (10 by default). */
#include "freestick_c.h"
#include <stdio.h>
#include <stdlib.h>
#if defined(_WIN32)
#include <windows.h>
static void pause_ms(int ms) { Sleep((DWORD)ms); }
#elif defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
/* IOHID and GameController deliver input through the main run loop. */
static void pause_ms(int ms) { CFRunLoopRunInMode(kCFRunLoopDefaultMode, ms / 1000.0, true); }
#else
#include <time.h>
static void pause_ms(int ms) { struct timespec t = {0, ms * 1000000L}; nanosleep(&t, NULL); }
#endif

static void describe(freestick_context *context, uint32_t id)
{
    freestick_device_info info = {sizeof(freestick_device_info)};
    char name[256];
    uint32_t length = 0;
    if (freestick_get_device_info(context, id, &info) != FREESTICK_OK)
        return;
    if (freestick_get_device_name(context, id, FREESTICK_NAME_DEVICE, name, sizeof(name), &length) != FREESTICK_OK)
        name[0] = 0;
    printf("Connected %u: %s (vendor %u, product %u), %u buttons, %u axes, %u inputs mapped\n", id, name,
           info.vendor_id, info.product_id, info.button_count, info.axis_count, info.input_count);
}

int main(int argc, char *argv[])
{
    const int seconds = argc > 1 ? atoi(argv[1]) : 10;
    freestick_context *context = NULL;
    freestick_event events[64];
    int elapsed;
    freestick_status status = freestick_create(NULL, &context);
    if (status != FREESTICK_OK) {
        fprintf(stderr, "freestick_create: %s\n", freestick_status_name(status));
        return 1;
    }
    printf("FreeStick %s: listening for %d seconds\n", freestick_core_version(), seconds);
    for (elapsed = 0; elapsed < seconds * 1000; elapsed += 10) {
        uint32_t count = 0, index;
        freestick_update(context);
        freestick_read_events(context, events, 64, sizeof(freestick_event), &count);
        for (index = 0; index < count; ++index) {
            const freestick_event *event = &events[index];
            if (event->type == FREESTICK_EVENT_CONNECTED)
                describe(context, event->device_id);
            else if (event->type == FREESTICK_EVENT_DISCONNECTED)
                printf("Disconnected %u\n", event->device_id);
            else if (event->type == FREESTICK_EVENT_BUTTON_DOWN)
                printf("Controller %u: input %d pressed\n", event->device_id, event->input);
            else if (event->type == FREESTICK_EVENT_OVERFLOW)
                printf("%u events lost\n", event->lost_count);
        }
        pause_ms(10);
    }
    freestick_destroy(context);
    return 0;
}
