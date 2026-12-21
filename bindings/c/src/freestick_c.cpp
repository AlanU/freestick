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
#include "freestick_c.h"
#include "freestick_c_internal.h"
#include "freestick.h"
#include "common/FSElementLabel.h"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <map>
#include <memory>
#include <new>
#include <string>
#include <thread>
#include <vector>
#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <pthread.h>
// From the Objective-C runtime, which FreeStick's Apple backends link.
extern "C" void * objc_autoreleasePoolPush(void);
extern "C" void objc_autoreleasePoolPop(void * pool);
#elif defined(__ANDROID__)
#include <unistd.h>
#endif

using namespace freestick;

namespace
{
    // The platform delivers controller callbacks on the main thread on Apple
    // platforms and Android, so the owner thread must be the main thread there.
    bool onPlatformInputThread()
    {
#if defined(__APPLE__)
        return pthread_main_np() != 0;
#elif defined(__ANDROID__)
        return gettid() == getpid();
#else
        return true;
#endif
    }

    const uint32_t defaultEventCapacity = 1024;

    // The contexts created on this thread and not yet destroyed, newest
    // first (freestick_destroy_all). Each thread has its own list, so no lock.
    thread_local freestick_context * threadContexts = NULL;
    const uint32_t maximumEventCapacity = 1u << 20;

    struct InputName
    {
        FSDeviceInput core;
        int32_t c;
    };

    // FreeStick's inputs and the C API's stable codes.
    const InputName inputNames[] = {
        {ButtonA, FREESTICK_INPUT_A},
        {ButtonB, FREESTICK_INPUT_B},
        {ButtonX, FREESTICK_INPUT_X},
        {ButtonY, FREESTICK_INPUT_Y},
        {LeftShoulder, FREESTICK_INPUT_LEFT_SHOULDER},
        {RightShoulder, FREESTICK_INPUT_RIGHT_SHOULDER},
        {LeftShoulder2, FREESTICK_INPUT_LEFT_SHOULDER2},
        {RightShoulder2, FREESTICK_INPUT_RIGHT_SHOULDER2},
        {ButtonSelect, FREESTICK_INPUT_SELECT},
        {ButtonStart, FREESTICK_INPUT_START},
        {Axis1Button, FREESTICK_INPUT_LEFT_STICK_BUTTON},
        {Axis2Button, FREESTICK_INPUT_RIGHT_STICK_BUTTON},
        {Button12, FREESTICK_INPUT_BUTTON12},
        {Button13, FREESTICK_INPUT_BUTTON13},
        {Button14, FREESTICK_INPUT_BUTTON14},
        {Button15, FREESTICK_INPUT_BUTTON15},
        {Button16, FREESTICK_INPUT_BUTTON16},
        {ButtonCenter, FREESTICK_INPUT_CENTER},
        {Button18, FREESTICK_INPUT_BUTTON18},
        {Button19, FREESTICK_INPUT_BUTTON19},
        {Button20, FREESTICK_INPUT_BUTTON20},
        {Button21, FREESTICK_INPUT_BUTTON21},
        {Button22, FREESTICK_INPUT_BUTTON22},
        {Button23, FREESTICK_INPUT_BUTTON23},
        {Button24, FREESTICK_INPUT_BUTTON24},
        {ButtonHome, FREESTICK_INPUT_HOME},
        {ButtonMisc1, FREESTICK_INPUT_MISC1},
        {DPadUp, FREESTICK_INPUT_DPAD_UP},
        {DPadDown, FREESTICK_INPUT_DPAD_DOWN},
        {DPadLeft, FREESTICK_INPUT_DPAD_LEFT},
        {DPadRight, FREESTICK_INPUT_DPAD_RIGHT},
        {XAxis, FREESTICK_INPUT_LEFT_X},
        {YAxis, FREESTICK_INPUT_LEFT_Y},
        {XAxis2, FREESTICK_INPUT_RIGHT_X},
        {YAxis2, FREESTICK_INPUT_RIGHT_Y},
        {XAxis3, FREESTICK_INPUT_X3},
        {YAxis3, FREESTICK_INPUT_Y3},
        {Trigger1, FREESTICK_INPUT_LEFT_TRIGGER},
        {Trigger2, FREESTICK_INPUT_RIGHT_TRIGGER},
        {Unknown_Button, FREESTICK_INPUT_UNKNOWN_BUTTON},
        {Unknown_Axis, FREESTICK_INPUT_UNKNOWN_AXIS},
        {Unknown_Dpad, FREESTICK_INPUT_UNKNOWN_DPAD},
        {Unknown, FREESTICK_INPUT_UNKNOWN},
        {CombinedTriggers, FREESTICK_INPUT_COMBINED_TRIGGERS},
        {CombinedTriggersReversed, FREESTICK_INPUT_COMBINED_TRIGGERS_REVERSED},
        {LastValueUp, FREESTICK_INPUT_LAST_VALUE_UP},
    };

    uint32_t clockFor(FSClockDomain domain)
    {
        switch (domain)
        {
        case FSClockAppleMachAbsolute: return FREESTICK_CLOCK_APPLE_MACH_ABSOLUTE;
        case FSClockAppleGameController: return FREESTICK_CLOCK_APPLE_GAME_CONTROLLER;
        case FSClockAndroidMonotonic: return FREESTICK_CLOCK_ANDROID_MONOTONIC;
        case FSClockBrowserPerformance: return FREESTICK_CLOCK_BROWSER_PERFORMANCE;
        default: return FREESTICK_CLOCK_UNKNOWN;
        }
    }

    void copySourceTime(const FSTimestamp & time, freestick_event & event)
    {
        if (!time.isAvailable())
            return;
        event.source_time = time.source == FSTimestampPolledSample ? FREESTICK_TIME_POLLED_SAMPLE
                                                                   : FREESTICK_TIME_OS_EVENT;
        event.source_time_ns = static_cast<int64_t>(time.nanoseconds);
        event.source_clock = clockFor(time.domain);
        event.source_resolution_ns = time.resolutionNanoseconds;
    }
}

int32_t freestick_c::cInput(FSDeviceInput input)
{
    for (const InputName & name : inputNames)
        if (name.core == input)
            return name.c;
    return FREESTICK_INPUT_NONE;
}

bool freestick_c::coreInput(int32_t input, FSDeviceInput & core)
{
    for (const InputName & name : inputNames)
    {
        if (name.c == input)
        {
            core = name.core;
            return true;
        }
    }
    return false;
}

struct freestick_context : public IFSJoystickListener, public IFSRawInputListener
{
    explicit freestick_context(uint32_t capacity, IFSDeviceManager * testManager)
        : owner(std::this_thread::get_id()), events(capacity), manager(testManager)
    {
        if (manager == NULL)
        {
            platformManager.reset(new FreeStickDeviceManager());
            manager = platformManager.get();
        }
    }

    std::thread::id owner;
    std::vector<freestick_event> events; // ring buffer
    size_t head = 0;
    size_t count = 0;
    uint64_t sequence = 0;
    uint32_t lost = 0;          // events lost since the queue filled
    bool rawInput = false;
    std::string lastError;
    std::unique_ptr<FreeStickDeviceManager> platformManager;
    IFSDeviceManager * manager;
    freestick_context * older = NULL; // this thread's contexts (threadContexts)
    freestick_context * newer = NULL;

    // Each connected controller's connection number and the state of its
    // mapped inputs (by freestick_input code), allocated when it connects.
    enum { inputSlots = FREESTICK_INPUT_RIGHT_TRIGGER + 1 };
    struct DeviceState
    {
        uint32_t connection = 0;
        std::vector<freestick_input_state> inputs;
        // Values the core passes on as 0 to 1, where it otherwise uses -1 to 1.
        bool pressure = false;     // buttons, which report how hard they are pressed
        bool zeroTriggers = false; // triggers
    };
    std::map<uint32_t, DeviceState> devices;
    uint32_t connections = 0;

    // The controller's state, made on first sight for a controller that was
    // connected before this context saw it. NULL when out of memory.
    DeviceState * deviceState(uint32_t deviceID, bool newConnection)
    {
        try
        {
            std::map<uint32_t, DeviceState>::iterator found = devices.find(deviceID);
            if (found != devices.end() && !newConnection)
                return &found->second;
            DeviceState & state = devices[deviceID];
            state.connection = ++connections;
            state.inputs.assign(inputSlots, freestick_input_state());
            FSDeviceCapabilities device;
            const bool known = manager->getDeviceCapabilities(deviceID, device);
            state.pressure = known && device.api == FSInputAPIGameController;
            state.zeroTriggers = state.pressure || (known && device.api == FSInputAPIWebGamepad &&
                                                    device.mappingSource == FSMappingPlatform);
            return &state;
        }
        catch (...)
        {
            devices.erase(deviceID);
            return NULL;
        }
    }

    // Queues an event; once the queue is full, later events are counted as
    // lost until the reader has made room for the overflow event.
    freestick_event * push(uint32_t type, idNumber deviceID)
    {
        ++sequence;
        if (lost > 0 || count == events.size())
        {
            ++lost;
            return NULL;
        }
        freestick_event & event = events[(head + count) % events.size()];
        ++count;
        std::memset(&event, 0, sizeof(event));
        event.sequence = sequence;
        event.observed_ns = freestick_now_ns();
        event.type = type;
        event.device_id = deviceID;
        return &event;
    }

    // The C API's value: 0 to 1 for buttons and triggers, on every backend.
    static float cValue(const DeviceState * state, FSDeviceInput input, FSEventAction action, bool button, float value)
    {
        const float half = (value + 1.0f) / 2.0f;
        if (button)
        {
            if (state != NULL && state->pressure)
                return value > 0.0f ? value : 0.0f;
            // A D-pad direction from a hat has the hat's value: go by the action.
            return action == FSInputRest ? 0.0f : action == FSInputPressed ? 1.0f : half;
        }
        if (FS_isTrigger(input))
            return state != NULL && state->zeroTriggers ? value : half;
        return input == Unknown_Button ? half : value;
    }

    void pushInput(uint32_t type, FSDeviceInputEvent & input)
    {
        const uint32_t deviceID = input.getDeviceID();
        DeviceState * state = deviceState(deviceID, false);
        const int32_t code = freestick_c::cInput(input.getInputType());
        const FSEventAction action = input.getEventAction();
        const uint32_t elementID = static_cast<uint32_t>(input.getControlID());
        const bool button = type == FREESTICK_EVENT_BUTTON_DOWN || type == FREESTICK_EVENT_BUTTON_UP;
        const float value = cValue(state, input.getInputType(), action, button, input.getNewInputValue());
        freestick_input_state * current =
            state != NULL && code > FREESTICK_INPUT_NONE && code < inputSlots ? &state->inputs[code] : NULL;
        uint32_t cAction = action == FSInputRest ? FREESTICK_ACTION_RELEASED
                         : action == FSInputPressed ? FREESTICK_ACTION_PRESSED
                         : FREESTICK_ACTION_CHANGED;
        uint32_t stateAction = cAction;
        if (button && current != NULL && (action == FSInputChanged || state->pressure))
        {
            // A button that reports its pressure: one press and one release,
            // with moves for the changes in between.
            const bool held = current->action == FREESTICK_ACTION_PRESSED;
            const bool down = action != FSInputRest && value > 0.0f;
            if (down == held && value == current->value)
                return;
            type = down == held ? FREESTICK_EVENT_MOVE : down ? FREESTICK_EVENT_BUTTON_DOWN : FREESTICK_EVENT_BUTTON_UP;
            stateAction = down ? FREESTICK_ACTION_PRESSED : FREESTICK_ACTION_RELEASED;
            cAction = down == held ? static_cast<uint32_t>(FREESTICK_ACTION_CHANGED) : stateAction;
        }
        const float previous = current != NULL ? current->value : 0.0f;
        freestick_event * event = push(type, deviceID);
        // The state is kept also when the event itself is lost.
        if (current != NULL)
        {
            current->sequence = sequence;
            current->observed_ns = event != NULL ? event->observed_ns : freestick_now_ns();
            current->input = code;
            current->action = stateAction;
            current->value = value;
            current->element_id = elementID;
        }
        if (event == NULL)
            return;
        event->connection = state != NULL ? state->connection : 0;
        event->element_id = elementID;
        event->input = code;
        event->action = cAction;
        event->value = value;
        event->previous_value = previous;
        copySourceTime(input.getSourceTimestamp(), *event);
    }

    void onConnect(FSBaseEvent event) override
    {
        DeviceState * state = deviceState(event.getDeviceID(), true);
        freestick_event * pushed = push(FREESTICK_EVENT_CONNECTED, event.getDeviceID());
        if (pushed != NULL && state != NULL)
            pushed->connection = state->connection;
    }
    void onDisconnect(FSBaseEvent event) override
    {
        std::map<uint32_t, DeviceState>::iterator found = devices.find(event.getDeviceID());
        freestick_event * pushed = push(FREESTICK_EVENT_DISCONNECTED, event.getDeviceID());
        if (found == devices.end())
            return;
        if (pushed != NULL)
            pushed->connection = found->second.connection;
        devices.erase(found);
    }
    void onButtonDown(FSDeviceInputEvent event) override { pushInput(FREESTICK_EVENT_BUTTON_DOWN, event); }
    void onButtonUp(FSDeviceInputEvent event) override { pushInput(FREESTICK_EVENT_BUTTON_UP, event); }
    void onStickMove(FSDeviceInputEvent event) override { pushInput(FREESTICK_EVENT_MOVE, event); }
    void onUnknownChanged(FSDeviceInputEvent event) override { pushInput(FREESTICK_EVENT_UNKNOWN_INPUT, event); }
    void onRawInput(const FSRawInputEvent & raw) override
    {
        DeviceState * state = deviceState(raw.deviceID, false);
        freestick_event * event = push(FREESTICK_EVENT_RAW_INPUT, raw.deviceID);
        if (event == NULL)
            return;
        event->connection = state != NULL ? state->connection : 0;
        event->element_id = raw.elementID;
        event->action = FREESTICK_ACTION_CHANGED;
        event->raw_value = raw.value;
        event->raw_minimum = raw.minimum;
        event->raw_maximum = raw.maximum;
        event->raw_value_source = freestick_c::cSource(raw.valueSource);
        copySourceTime(raw.sourceTimestamp, *event);
    }

    freestick_status fail(freestick_status status, const char * message)
    {
        lastError = message;
        return status;
    }
};

namespace
{
    const unsigned int listenedEvents = FS_JOYSTICK_CONNECTED_EVENT | FS_JOYSTICK_DISCONNECT_EVENT | FS_BUTTON_EVENT |
                                        FS_AXIS_EVENT | FS_TRIGGER_EVENT | FS_UNKNOWN_EVENT;

    // Checks the context and the thread, and clears the last error.
    freestick_status enter(freestick_context * context)
    {
        if (context == NULL)
            return FREESTICK_ERROR_INVALID_ARGUMENT;
        if (std::this_thread::get_id() != context->owner)
            return FREESTICK_ERROR_WRONG_THREAD;  // lastError belongs to the owner thread: not touched
        context->lastError.clear();
        return FREESTICK_OK;
    }

    bool connected(freestick_context * context, uint32_t deviceID)
    {
        return context->manager->getDevice(deviceID) != NULL;
    }
}

uint32_t freestick_c::cSource(FSInfoSource source)
{
    switch (source)
    {
    case FSInfoHardware: return FREESTICK_SOURCE_DEVICE;
    case FSInfoPlatform: return FREESTICK_SOURCE_PLATFORM;
    case FSInfoMapping: return FREESTICK_SOURCE_MAPPING;
    case FSInfoObserved: return FREESTICK_SOURCE_OBSERVED;
    case FSInfoSubstitute: return FREESTICK_SOURCE_SUBSTITUTE;
    default: return FREESTICK_SOURCE_UNKNOWN;
    }
}

namespace
{
    uint32_t cMappingSource(FSMappingSource source)
    {
        switch (source)
        {
        case FSMappingApplication: return FREESTICK_MAPPING_APPLICATION;
        case FSMappingBuiltIn: return FREESTICK_MAPPING_BUILT_IN;
        case FSMappingPlatform: return FREESTICK_MAPPING_PLATFORM;
        case FSMappingProvider: return FREESTICK_MAPPING_PROVIDER;
        case FSMappingCommunity: return FREESTICK_MAPPING_COMMUNITY;
        case FSMappingAutomatic: return FREESTICK_MAPPING_AUTOMATIC;
        default: return FREESTICK_MAPPING_NONE;
        }
    }

    uint32_t cAPI(FSInputAPI api)
    {
        switch (api)
        {
        case FSInputAPIIOHID: return FREESTICK_API_IOHID;
        case FSInputAPIGameController: return FREESTICK_API_GAME_CONTROLLER;
        case FSInputAPIXInput: return FREESTICK_API_XINPUT;
        case FSInputAPIDirectInput: return FREESTICK_API_DIRECTINPUT;
        case FSInputAPIAndroid: return FREESTICK_API_ANDROID;
        case FSInputAPIWebHID: return FREESTICK_API_WEBHID;
        case FSInputAPIWebGamepad: return FREESTICK_API_WEB_GAMEPAD;
        case FSInputAPIHIDRaw: return FREESTICK_API_HIDRAW;
        case FSInputAPIEvdev: return FREESTICK_API_EVDEV;
        default: return FREESTICK_API_UNKNOWN;
        }
    }

    uint32_t cKind(FSElementKind kind)
    {
        switch (kind)
        {
        case FSElementButton: return FREESTICK_ELEMENT_BUTTON;
        case FSElementAxis: return FREESTICK_ELEMENT_AXIS;
        case FSElementHat: return FREESTICK_ELEMENT_HAT;
        case FSElementTrigger: return FREESTICK_ELEMENT_TRIGGER;
        default: return FREESTICK_ELEMENT_UNKNOWN;
        }
    }

    uint32_t cVibration(unsigned int support)
    {
        uint32_t flags = 0;
        if (support & FSVibrationStrength) flags |= FREESTICK_VIBRATION_STRENGTH;
        if (support & FSVibrationSeparateMotors) flags |= FREESTICK_VIBRATION_SEPARATE_MOTORS;
        if (support & FSVibrationDuration) flags |= FREESTICK_VIBRATION_DURATION;
        if (support & FSVibrationStop) flags |= FREESTICK_VIBRATION_STOP;
        return flags;
    }

    // Copies a string with its NUL, when it fits.
    freestick_status copyString(const std::string & text, char * buffer, uint32_t capacity, uint32_t * out_length)
    {
        *out_length = static_cast<uint32_t>(text.size());
        if (text.size() >= capacity)
            return capacity == 0 && text.empty() ? FREESTICK_OK : FREESTICK_ERROR_BUFFER_TOO_SMALL;
        std::memcpy(buffer, text.c_str(), text.size() + 1);
        return FREESTICK_OK;
    }

    // Copies a C struct the caller sized: only the bytes both sides know.
    template <typename T> void copySized(const T & full, void * out, uint32_t size)
    {
        std::memcpy(out, &full, std::min<size_t>(size, sizeof(T)));
    }
}

freestick_status freestick_c::createWithManager(const freestick_options * options, IFSDeviceManager * manager,
                                                freestick_context ** out_context, bool anyThread)
{
    if (out_context == NULL)
        return FREESTICK_ERROR_INVALID_ARGUMENT;
    *out_context = NULL;
    uint32_t capacity = defaultEventCapacity;
    bool rawInput = false;
    uint32_t disabledFallbacks = 0;
    if (options != NULL)
    {
        if (options->struct_size < sizeof(uint32_t) * 2)
            return FREESTICK_ERROR_INVALID_ARGUMENT;
        if ((options->api_version >> 16) != FREESTICK_C_VERSION_MAJOR)
            return FREESTICK_ERROR_VERSION_MISMATCH;
        if (options->struct_size >= sizeof(uint32_t) * 3 && options->event_capacity != 0)
            capacity = options->event_capacity;
        if (options->struct_size >= sizeof(uint32_t) * 4)
            rawInput = options->raw_input != 0;
        if (options->struct_size >= sizeof(uint32_t) * 5)
            disabledFallbacks = options->disabled_fallbacks;
    }
    if (capacity > maximumEventCapacity)
        return FREESTICK_ERROR_INVALID_ARGUMENT;
    if (manager == NULL && !anyThread && !onPlatformInputThread())
        return FREESTICK_ERROR_WRONG_THREAD;
    freestick_context * context = new (std::nothrow) freestick_context(capacity, manager);
    if (context == NULL)
        return FREESTICK_ERROR_OUT_OF_MEMORY;
    context->manager->ListenForAllJoysticksForEventTypes(listenedEvents, *context);
    static_assert(static_cast<int>(FREESTICK_FALLBACK_COMMUNITY) == static_cast<int>(FSFallbackCommunity) &&
                  static_cast<int>(FREESTICK_FALLBACK_AUTOMATIC) == static_cast<int>(FSFallbackAutomatic), "the same flags");
    context->manager->setFallbackMappings(FSFallbackAll & ~disabledFallbacks);
    if (manager == NULL)
        context->manager->init();
    if (rawInput)
    {
        context->rawInput = true;
        context->manager->addRawInputListener(*context);
    }
    context->older = threadContexts;
    if (threadContexts != NULL)
        threadContexts->newer = context;
    threadContexts = context;
    *out_context = context;
    return FREESTICK_OK;
}

extern "C" {

uint32_t freestick_api_version(void) { return FREESTICK_C_VERSION; }

const char * freestick_core_version(void) { return FF_Version; }

const char * freestick_status_name(freestick_status status)
{
    switch (status)
    {
    case FREESTICK_OK: return "ok";
    case FREESTICK_ERROR_INVALID_ARGUMENT: return "invalid argument";
    case FREESTICK_ERROR_NOT_FOUND: return "not found";
    case FREESTICK_ERROR_BUFFER_TOO_SMALL: return "buffer too small";
    case FREESTICK_ERROR_UNSUPPORTED: return "unsupported";
    case FREESTICK_ERROR_VERSION_MISMATCH: return "version mismatch";
    case FREESTICK_ERROR_WRONG_THREAD: return "wrong thread";
    case FREESTICK_ERROR_OUT_OF_MEMORY: return "out of memory";
    case FREESTICK_ERROR_INTERNAL: return "internal error";
    default: return "unknown status";
    }
}

int64_t freestick_now_ns(void)
{
    return static_cast<int64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                    std::chrono::steady_clock::now().time_since_epoch()).count());
}

freestick_status freestick_create(const freestick_options * options, freestick_context ** out_context)
{
    return freestick_c::createWithManager(options, NULL, out_context);
}

void freestick_destroy(freestick_context * context)
{
    if (context == NULL || std::this_thread::get_id() != context->owner)
        return;  // destroying from another thread would run FreeStick there
    if (context->rawInput)
        context->manager->removeRawInputListener(*context);
    context->manager->UnListenForAllJoysticksForEventTypes(listenedEvents, *context);
    // The owner thread created it, so it is in this thread's list.
    if (context->newer != NULL)
        context->newer->older = context->older;
    else
        threadContexts = context->older;
    if (context->older != NULL)
        context->older->newer = context->newer;
    delete context;
}

uint32_t freestick_destroy_all(void)
{
    uint32_t destroyed = 0;
    while (threadContexts != NULL)
    {
        freestick_destroy(threadContexts);  // removes it from the list
        ++destroyed;
    }
    return destroyed;
}

freestick_status freestick_update(freestick_context * context)
{
    freestick_status status = enter(context);
    if (status != FREESTICK_OK)
        return status;
    context->manager->update();
    return FREESTICK_OK;
}

freestick_status freestick_wait(freestick_context * context, uint32_t timeout_ms, uint32_t * out_count)
{
    freestick_status status = enter(context);
    if (status != FREESTICK_OK)
        return status;
    if (out_count == NULL)
        return context->fail(FREESTICK_ERROR_INVALID_ARGUMENT, "out_count is null");
#if defined(__EMSCRIPTEN__) || defined(__ANDROID__)
    (void)timeout_ms;
    *out_count = static_cast<uint32_t>(context->count);
    return context->fail(FREESTICK_ERROR_UNSUPPORTED, "input cannot arrive here while the main thread waits");
#else
    using std::chrono::steady_clock;
    using std::chrono::milliseconds;
    const steady_clock::time_point end = steady_clock::now() + milliseconds(timeout_ms);
    const steady_clock::duration interval = milliseconds(4);  // for backends that poll
    for (;;)
    {
#if defined(__APPLE__)
        // Without an application object nothing else empties a pool here.
        void * const pool = objc_autoreleasePoolPush();
#endif
        context->manager->update();
        const steady_clock::duration left = end - steady_clock::now();
        const bool done = context->count > 0 || left <= steady_clock::duration::zero();
        if (!done)
        {
            const steady_clock::duration pause = std::min(left, interval);
#if defined(__APPLE__)
            const CFTimeInterval seconds = std::chrono::duration<double>(pause).count();
            // Finished: the run loop has nothing to wait for and returns at once.
            if (CFRunLoopRunInMode(kCFRunLoopDefaultMode, seconds, true) == kCFRunLoopRunFinished)
                std::this_thread::sleep_for(pause);
#else
            std::this_thread::sleep_for(pause);
#endif
        }
#if defined(__APPLE__)
        objc_autoreleasePoolPop(pool);
#endif
        if (done)
            break;
    }
    *out_count = static_cast<uint32_t>(context->count);
    return FREESTICK_OK;
#endif
}

const char * freestick_last_error(freestick_context * context)
{
    if (context == NULL || std::this_thread::get_id() != context->owner)
        return "";
    return context->lastError.c_str();
}

freestick_status freestick_read_events(freestick_context * context, freestick_event * events, uint32_t capacity,
                                       uint32_t event_size, uint32_t * out_count)
{
    freestick_status status = enter(context);
    if (status != FREESTICK_OK)
        return status;
    if (out_count == NULL || (events == NULL && capacity > 0) || event_size < sizeof(freestick_event))
        return context->fail(FREESTICK_ERROR_INVALID_ARGUMENT, "events, out_count or event_size is invalid");
    uint32_t written = 0;
    unsigned char * out = reinterpret_cast<unsigned char *>(events);
    while (written < capacity && context->count > 0)
    {
        std::memcpy(out + static_cast<size_t>(written) * event_size, &context->events[context->head], sizeof(freestick_event));
        context->head = (context->head + 1) % context->events.size();
        --context->count;
        ++written;
    }
    if (written < capacity && context->count == 0 && context->lost > 0)
    {
        freestick_event overflow;
        std::memset(&overflow, 0, sizeof(overflow));
        overflow.type = FREESTICK_EVENT_OVERFLOW;
        overflow.sequence = context->sequence;
        overflow.observed_ns = freestick_now_ns();
        overflow.lost_count = context->lost;
        std::memcpy(out + static_cast<size_t>(written) * event_size, &overflow, sizeof(overflow));
        context->lost = 0;
        ++written;
    }
    *out_count = written;
    return FREESTICK_OK;
}

freestick_status freestick_set_raw_input(freestick_context * context, uint32_t enabled)
{
    freestick_status status = enter(context);
    if (status != FREESTICK_OK)
        return status;
    const bool enable = enabled != 0;
    if (enable == context->rawInput)
        return FREESTICK_OK;
    if (enable)
        context->manager->addRawInputListener(*context);
    else
        context->manager->removeRawInputListener(*context);
    context->rawInput = enable;
    return FREESTICK_OK;
}

freestick_status freestick_get_device_ids(freestick_context * context, uint32_t * ids, uint32_t capacity,
                                          uint32_t * out_count)
{
    freestick_status status = enter(context);
    if (status != FREESTICK_OK)
        return status;
    if (out_count == NULL || (ids == NULL && capacity > 0))
        return context->fail(FREESTICK_ERROR_INVALID_ARGUMENT, "ids or out_count is null");
    std::vector<idNumber> connected;
    context->manager->getDeviceIDs(connected);
    *out_count = static_cast<uint32_t>(connected.size());
    for (size_t index = 0; index < connected.size() && index < capacity; ++index)
        ids[index] = connected[index];
    return connected.size() > capacity ? FREESTICK_ERROR_BUFFER_TOO_SMALL : FREESTICK_OK;
}

freestick_status freestick_get_device_info(freestick_context * context, uint32_t device_id,
                                           freestick_device_info * info)
{
    freestick_status status = enter(context);
    if (status != FREESTICK_OK)
        return status;
    if (info == NULL || info->struct_size < sizeof(uint32_t) * 2)
        return context->fail(FREESTICK_ERROR_INVALID_ARGUMENT, "info is null or its struct_size is too small");
    FSDeviceCapabilities capabilities;
    if (!context->manager->getDeviceCapabilities(device_id, capabilities))
        return context->fail(FREESTICK_ERROR_NOT_FOUND, "no controller with this ID is connected");
    freestick_device_info full;
    std::memset(&full, 0, sizeof(full));
    full.struct_size = info->struct_size;
    full.device_id = device_id;
    full.api = cAPI(capabilities.api);
    full.vendor_id = capabilities.vendorID;
    full.product_id = capabilities.productID;
    full.vendor_id_source = freestick_c::cSource(capabilities.vendorIDSource);
    full.product_id_source = freestick_c::cSource(capabilities.productIDSource);
    full.vendor_name_source = freestick_c::cSource(capabilities.vendorNameSource);
    full.product_name_source = freestick_c::cSource(capabilities.productNameSource);
    full.element_count = capabilities.buttonCount + capabilities.axisCount + capabilities.hatCount +
                         capabilities.triggerCount + capabilities.unknownCount;
    full.button_count = capabilities.buttonCount;
    full.axis_count = capabilities.axisCount;
    full.hat_count = capabilities.hatCount;
    full.trigger_count = capabilities.triggerCount;
    full.unknown_count = capabilities.unknownCount;
    full.elements_source = freestick_c::cSource(capabilities.elementsSource);
    uint32_t inputs = 0;
    for (FSDeviceInput input : capabilities.inputs)
        inputs += freestick_c::cInput(input) != FREESTICK_INPUT_NONE ? 1 : 0;
    full.input_count = inputs;
    full.mapping_source = cMappingSource(capabilities.mappingSource);
    full.raw_value_source = freestick_c::cSource(capabilities.rawValueSource);
    full.force_feedback = capabilities.forceFeedback ? 1 : 0;
    full.vibration = cVibration(capabilities.vibrationSupport);
    const freestick_context::DeviceState * state = context->deviceState(device_id, false);
    if (state == NULL)
        return context->fail(FREESTICK_ERROR_OUT_OF_MEMORY, "out of memory");
    full.connection = state->connection;
    copySized(full, info, info->struct_size);
    return FREESTICK_OK;
}

freestick_status freestick_get_device_name(freestick_context * context, uint32_t device_id, uint32_t which,
                                           char * buffer, uint32_t capacity, uint32_t * out_length)
{
    freestick_status status = enter(context);
    if (status != FREESTICK_OK)
        return status;
    if (out_length == NULL || (buffer == NULL && capacity > 0) || which > FREESTICK_NAME_PRODUCT)
        return context->fail(FREESTICK_ERROR_INVALID_ARGUMENT, "buffer, out_length or which is invalid");
    FSDeviceCapabilities capabilities;
    if (!context->manager->getDeviceCapabilities(device_id, capabilities))
        return context->fail(FREESTICK_ERROR_NOT_FOUND, "no controller with this ID is connected");
    const std::string & name = which == FREESTICK_NAME_VENDOR ? capabilities.vendorName
                             : which == FREESTICK_NAME_PRODUCT ? capabilities.productName
                             : capabilities.name;
    return copyString(name, buffer, capacity, out_length);
}

freestick_status freestick_element_label(uint32_t usage_page, uint32_t usage, char * buffer, uint32_t capacity,
                                         uint32_t * out_length)
{
    if (out_length == NULL || (buffer == NULL && capacity > 0))
        return FREESTICK_ERROR_INVALID_ARGUMENT;
    const bool isUsage = usage_page <= 0xffff && usage <= 0xffff;
    return copyString(isUsage ? FSElementLabel(static_cast<uint16_t>(usage_page), static_cast<uint16_t>(usage))
                              : std::string(), buffer, capacity, out_length);
}

freestick_status freestick_get_device_inputs(freestick_context * context, uint32_t device_id, int32_t * inputs,
                                             uint32_t capacity, uint32_t * out_count)
{
    freestick_status status = enter(context);
    if (status != FREESTICK_OK)
        return status;
    if (out_count == NULL || (inputs == NULL && capacity > 0))
        return context->fail(FREESTICK_ERROR_INVALID_ARGUMENT, "inputs or out_count is null");
    FSDeviceCapabilities capabilities;
    if (!context->manager->getDeviceCapabilities(device_id, capabilities))
        return context->fail(FREESTICK_ERROR_NOT_FOUND, "no controller with this ID is connected");
    std::vector<int32_t> codes;
    for (FSDeviceInput input : capabilities.inputs)
    {
        const int32_t code = freestick_c::cInput(input);
        if (code != FREESTICK_INPUT_NONE)
            codes.push_back(code);
    }
    std::sort(codes.begin(), codes.end());
    *out_count = static_cast<uint32_t>(codes.size());
    for (size_t index = 0; index < codes.size() && index < capacity; ++index)
        inputs[index] = codes[index];
    return codes.size() > capacity ? FREESTICK_ERROR_BUFFER_TOO_SMALL : FREESTICK_OK;
}

freestick_status freestick_get_elements(freestick_context * context, uint32_t device_id,
                                        freestick_element_info * elements, uint32_t capacity, uint32_t element_size,
                                        uint32_t * out_count)
{
    freestick_status status = enter(context);
    if (status != FREESTICK_OK)
        return status;
    if (out_count == NULL || (elements == NULL && capacity > 0) || element_size < sizeof(freestick_element_info))
        return context->fail(FREESTICK_ERROR_INVALID_ARGUMENT, "elements, out_count or element_size is invalid");
    std::vector<FSElementCapabilities> found;
    if (!context->manager->getElementCapabilities(device_id, found))
        return context->fail(FREESTICK_ERROR_NOT_FOUND, "no controller with this ID is connected");
    std::sort(found.begin(), found.end(),
              [](const FSElementCapabilities & a, const FSElementCapabilities & b) { return a.elementID < b.elementID; });
    *out_count = static_cast<uint32_t>(found.size());
    unsigned char * out = reinterpret_cast<unsigned char *>(elements);
    for (size_t index = 0; index < found.size() && index < capacity; ++index)
    {
        const FSElementCapabilities & element = found[index];
        freestick_element_info info;
        std::memset(&info, 0, sizeof(info));
        info.element_id = element.elementID;
        info.kind = cKind(element.kind);
        info.kind_source = freestick_c::cSource(element.kindSource);
        info.minimum = element.minimum;
        info.maximum = element.maximum;
        info.range_source = freestick_c::cSource(element.rangeSource);
        info.usage_page = element.usagePage;
        info.usage = element.usage;
        info.usage_source = freestick_c::cSource(element.usageSource);
        info.mapping_source = cMappingSource(element.mappingSource);
        info.has_reported_value = element.hasReportedValue ? 1 : 0;
        for (FSDeviceInput input : element.inputs)
        {
            const int32_t code = freestick_c::cInput(input);
            if (code == FREESTICK_INPUT_NONE)
                continue;
            if (info.input_count < FREESTICK_ELEMENT_MAX_INPUTS)
                info.inputs[info.input_count] = code;
            ++info.input_count;
        }
        std::memcpy(out + index * element_size, &info, sizeof(info));
    }
    return found.size() > capacity ? FREESTICK_ERROR_BUFFER_TOO_SMALL : FREESTICK_OK;
}

freestick_status freestick_get_input_states(freestick_context * context, uint32_t device_id,
                                            freestick_input_state * states, uint32_t capacity, uint32_t state_size,
                                            uint32_t * out_count)
{
    freestick_status status = enter(context);
    if (status != FREESTICK_OK)
        return status;
    if (out_count == NULL || (states == NULL && capacity > 0) || state_size < sizeof(freestick_input_state))
        return context->fail(FREESTICK_ERROR_INVALID_ARGUMENT, "states, out_count or state_size is invalid");
    FSDeviceCapabilities capabilities;
    if (!context->manager->getDeviceCapabilities(device_id, capabilities))
        return context->fail(FREESTICK_ERROR_NOT_FOUND, "no controller with this ID is connected");
    const freestick_context::DeviceState * state = context->deviceState(device_id, false);
    if (state == NULL)
        return context->fail(FREESTICK_ERROR_OUT_OF_MEMORY, "out of memory");
    // The controller's inputs, and any other mapped input that has reported.
    bool listed[freestick_context::inputSlots] = {};
    for (FSDeviceInput input : capabilities.inputs)
    {
        const int32_t code = freestick_c::cInput(input);
        if (code > FREESTICK_INPUT_NONE && code < freestick_context::inputSlots)
            listed[code] = true;
    }
    uint32_t written = 0;
    unsigned char * out = reinterpret_cast<unsigned char *>(states);
    for (int32_t code = 1; code < freestick_context::inputSlots; ++code)
    {
        if (!listed[code] && state->inputs[code].sequence == 0)
            continue;
        if (written < capacity)
        {
            freestick_input_state current = state->inputs[code];
            current.input = code;
            std::memcpy(out + static_cast<size_t>(written) * state_size, &current, sizeof(current));
        }
        ++written;
    }
    *out_count = written;
    return written > capacity ? FREESTICK_ERROR_BUFFER_TOO_SMALL : FREESTICK_OK;
}

freestick_status freestick_add_button_mapping(freestick_context * context, uint32_t vendor_id, uint32_t product_id,
                                              uint32_t element_id, int32_t input)
{
    freestick_status status = enter(context);
    if (status != FREESTICK_OK)
        return status;
    FSDeviceInput core;
    if (!freestick_c::coreInput(input, core) || core == LastValueUp || FS_isCombinedTriggers(core) ||
        core == Unknown)
        return context->fail(FREESTICK_ERROR_INVALID_ARGUMENT, "input is not a button, axis, D-pad or trigger input");
    context->manager->addMapping(vendor_id, product_id, element_id, core);
    return FREESTICK_OK;
}

freestick_status freestick_add_range_mapping(freestick_context * context, uint32_t vendor_id, uint32_t product_id,
                                             uint32_t element_id, int32_t minimum, int32_t maximum, int32_t input,
                                             uint32_t action)
{
    freestick_status status = enter(context);
    if (status != FREESTICK_OK)
        return status;
    FSDeviceInput core;
    if (!freestick_c::coreInput(input, core) || core == Unknown || minimum > maximum ||
        action > FREESTICK_ACTION_CHANGED)
        return context->fail(FREESTICK_ERROR_INVALID_ARGUMENT, "input, range or action is invalid");
    const FSEventAction coreAction = action == FREESTICK_ACTION_RELEASED ? FSInputRest
                                   : action == FREESTICK_ACTION_PRESSED ? FSInputPressed
                                   : FSInputChanged;
    context->manager->addMapping(vendor_id, product_id, element_id, minimum, maximum, core, coreAction);
    return FREESTICK_OK;
}

freestick_status freestick_remove_mappings(freestick_context * context, uint32_t vendor_id, uint32_t product_id)
{
    freestick_status status = enter(context);
    if (status != FREESTICK_OK)
        return status;
    context->manager->removeMappings(vendor_id, product_id);
    return FREESTICK_OK;
}

freestick_status freestick_get_mapping_source(freestick_context * context, uint32_t vendor_id, uint32_t product_id,
                                              uint32_t * out_source)
{
    freestick_status status = enter(context);
    if (status != FREESTICK_OK)
        return status;
    if (out_source == NULL)
        return context->fail(FREESTICK_ERROR_INVALID_ARGUMENT, "out_source is null");
    *out_source = cMappingSource(context->manager->getMappingSource(vendor_id, product_id));
    return FREESTICK_OK;
}

freestick_status freestick_load_community_mappings(freestick_context * context, const char * text, uint32_t length,
                                                   uint32_t * out_count)
{
    freestick_status status = enter(context);
    if (status != FREESTICK_OK)
        return status;
    if (text == NULL || out_count == NULL)
        return context->fail(FREESTICK_ERROR_INVALID_ARGUMENT, "text or out_count is null");
    *out_count = static_cast<uint32_t>(context->manager->loadCommunityMappings(text, length));
    if (*out_count == 0)
        return context->fail(FREESTICK_ERROR_INVALID_ARGUMENT, "the text has no controller mappings FreeStick can use");
    return FREESTICK_OK;
}

freestick_status freestick_rumble(freestick_context * context, uint32_t device_id)
{
    freestick_status status = enter(context);
    if (status != FREESTICK_OK)
        return status;
    if (!connected(context, device_id))
        return context->fail(FREESTICK_ERROR_NOT_FOUND, "no controller with this ID is connected");
    context->manager->vibrateController(device_id);
    return FREESTICK_OK;
}

freestick_status freestick_vibrate(freestick_context * context, uint32_t device_id, float weak, float strong,
                                   uint32_t duration_ms)
{
    freestick_status status = enter(context);
    if (status != FREESTICK_OK)
        return status;
    if (!(weak >= 0.0f && weak <= 1.0f && strong >= 0.0f && strong <= 1.0f) || duration_ms == 0)
        return context->fail(FREESTICK_ERROR_INVALID_ARGUMENT, "strengths must be 0 to 1 and the duration above 0");
    if (!connected(context, device_id))
        return context->fail(FREESTICK_ERROR_NOT_FOUND, "no controller with this ID is connected");
    if (!context->manager->vibrateControllerMotors(device_id, weak, strong, duration_ms))
        return context->fail(FREESTICK_ERROR_UNSUPPORTED, "the controller cannot vibrate this way");
    return FREESTICK_OK;
}

freestick_status freestick_stop_vibration(freestick_context * context, uint32_t device_id)
{
    freestick_status status = enter(context);
    if (status != FREESTICK_OK)
        return status;
    if (!connected(context, device_id))
        return context->fail(FREESTICK_ERROR_NOT_FOUND, "no controller with this ID is connected");
    context->manager->stopVibratingController(device_id);
    return FREESTICK_OK;
}

} // extern "C"
