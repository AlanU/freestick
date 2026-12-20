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
// Listener registration: stopping and listening again.
#include "FSTestSupport.h"

using namespace fstest;

namespace
{
    const unsigned int allEvents = FS_JOYSTICK_CONNECTED_EVENT | FS_JOYSTICK_DISCONNECT_EVENT | FS_BUTTON_EVENT |
                                   FS_AXIS_EVENT | FS_TRIGGER_EVENT | FS_UNKNOWN_EVENT;
}

FS_TEST(listener_listens_again_after_stopping)
{
    // Stopping is completed at the next event; listening again before then
    // must keep the new registration.
    TestManager manager;
    manager.init();
    EventRecorder recorder;
    manager.ListenForAllJoysticksForEventTypes(allEvents, recorder);
    manager.UnListenForAllJoysticksForEventTypes(allEvents, recorder);
    manager.ListenForAllJoysticksForEventTypes(allEvents, recorder);
    const idNumber id = manager.connect(UnknownVendor, UnknownProduct, {{ButtonElement1, 0, 1}});
    manager.send(id, ButtonElement1, 1);
    manager.send(id, ButtonElement1, 0);
    FS_CHECK(recorder.count('c') == 1);
    FS_CHECK(recorder.count('?') == 2);
}

FS_TEST(listener_stopped_receives_nothing)
{
    TestManager manager;
    manager.init();
    EventRecorder stopped;
    EventRecorder listening;
    manager.ListenForAllJoysticksForEventTypes(allEvents, stopped);
    manager.ListenForAllJoysticksForEventTypes(allEvents, listening);
    manager.UnListenForAllJoysticksForEventTypes(allEvents, stopped);
    const idNumber id = manager.connect(UnknownVendor, UnknownProduct, {{ButtonElement1, 0, 1}});
    manager.send(id, ButtonElement1, 1);
    FS_CHECK(stopped.events.empty());
    FS_CHECK(listening.count('c') == 1 && listening.count('?') == 1);
}
