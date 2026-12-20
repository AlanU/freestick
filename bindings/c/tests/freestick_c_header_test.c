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
/* The header compiles as C on its own, and the shared library links and
 * answers without a context. */
#include "freestick_c.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    uint32_t count = 0;
    if (freestick_api_version() != FREESTICK_C_VERSION)
        return 1;
    if (freestick_update(NULL) != FREESTICK_ERROR_INVALID_ARGUMENT)
        return 2;
    if (freestick_read_events(NULL, NULL, 0, sizeof(freestick_event), &count) != FREESTICK_ERROR_INVALID_ARGUMENT)
        return 3;
    if (strcmp(freestick_status_name(FREESTICK_OK), "ok") != 0)
        return 4;
    printf("FreeStick %s, C API %u.%u.%u\n", freestick_core_version(), freestick_api_version() >> 16,
           (freestick_api_version() >> 8) & 0xff, freestick_api_version() & 0xff);
    return 0;
}
