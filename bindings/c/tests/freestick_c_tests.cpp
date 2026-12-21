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
// The C API driven with controller-free test devices (tests/FSTestSupport.h).
#include "FSTestSupport.h"
#include "freestick_c.h"
#include "freestick_c_internal.h"
#include <cstddef>
#include <cstring>
#include <iostream>
#include <thread>

using namespace fstest;

// The structs' layouts are part of the ABI: bindings (Dart FFI, the browser
// module's readers) rely on these sizes, with only 4- and 8-byte fields.
static_assert(sizeof(freestick_options) == 20, "freestick_options layout");
static_assert(sizeof(freestick_event) == 88, "freestick_event layout");
static_assert(sizeof(freestick_device_info) == 88, "freestick_device_info layout");
static_assert(sizeof(freestick_input_state) == 32, "freestick_input_state layout");
static_assert(sizeof(freestick_element_info) == 80, "freestick_element_info layout");
static_assert(offsetof(freestick_event, type) == 24 && offsetof(freestick_event, value) == 44 &&
              offsetof(freestick_event, lost_count) == 80 && offsetof(freestick_event, connection) == 84,
              "freestick_event field offsets");
static_assert(offsetof(freestick_device_info, connection) == 84 && offsetof(freestick_input_state, input) == 16 &&
              offsetof(freestick_input_state, element_id) == 28, "field offsets");

namespace
{
    struct TestCase { const char * name; TestFunction function; };
    std::vector<TestCase> & tests() { static std::vector<TestCase> all; return all; }

    // A context around a test manager the test drives.
    struct Fixture
    {
        TestManager manager;
        freestick_context * context = NULL;
        explicit Fixture(uint32_t capacity = 0, uint32_t raw = 0)
        {
            manager.init();
            freestick_options options;
            std::memset(&options, 0, sizeof(options));
            options.struct_size = sizeof(options);
            options.api_version = FREESTICK_C_VERSION;
            options.event_capacity = capacity;
            options.raw_input = raw;
            FS_CHECK(freestick_c::createWithManager(&options, &manager, &context) == FREESTICK_OK);
        }
        ~Fixture() { freestick_destroy(context); }
        std::vector<freestick_event> read(uint32_t capacity = 64)
        {
            std::vector<freestick_event> events(capacity);
            uint32_t count = 0;
            FS_CHECK(freestick_read_events(context, events.data(), capacity, sizeof(freestick_event), &count) == FREESTICK_OK);
            events.resize(count);
            return events;
        }
    };

    const std::vector<ElementSpec> f310 = {{0x00090001, 0, 1}, {0x0009000c, 0, 1}, {0x00010032, 0, 255},
                                           {0x00010030, -32768, 32767}};
}

fstest::TestRegistrar::TestRegistrar(const char * name, TestFunction function)
{
    TestCase test = {name, function};
    tests().push_back(test);
}

void fstest::fail(const char * file, int line, const char * expression)
{
    std::ostringstream message;
    message << file << ":" << line << ": " << expression;
    throw std::runtime_error(message.str());
}

FS_TEST(c_versions_and_names)
{
    FS_CHECK(freestick_api_version() == FREESTICK_C_VERSION);
    FS_CHECK(std::strlen(freestick_core_version()) > 0);
    FS_CHECK(std::strcmp(freestick_status_name(FREESTICK_ERROR_WRONG_THREAD), "wrong thread") == 0);
    FS_CHECK(std::strcmp(freestick_status_name(999), "unknown status") == 0);
    const int64_t first = freestick_now_ns();
    FS_CHECK(freestick_now_ns() >= first);
}

FS_TEST(c_create_rejects_bad_options)
{
    TestManager manager;
    manager.init();
    freestick_context * context = reinterpret_cast<freestick_context *>(1);
    freestick_options options;
    std::memset(&options, 0, sizeof(options));
    options.struct_size = sizeof(options);
    options.api_version = (FREESTICK_C_VERSION_MAJOR + 1) << 16;
    FS_CHECK(freestick_c::createWithManager(&options, &manager, &context) == FREESTICK_ERROR_VERSION_MISMATCH);
    FS_CHECK(context == NULL);
    options.api_version = FREESTICK_C_VERSION;
    options.struct_size = 4;
    FS_CHECK(freestick_c::createWithManager(&options, &manager, &context) == FREESTICK_ERROR_INVALID_ARGUMENT);
    FS_CHECK(freestick_create(NULL, NULL) == FREESTICK_ERROR_INVALID_ARGUMENT);
    // A caller built with an older, shorter options struct.
    options.struct_size = sizeof(uint32_t) * 2;
    FS_CHECK(freestick_c::createWithManager(&options, &manager, &context) == FREESTICK_OK);
    freestick_destroy(context);
    freestick_destroy(NULL);
}

FS_TEST(c_null_and_invalid_arguments)
{
    Fixture fixture;
    uint32_t count = 0;
    FS_CHECK(freestick_update(NULL) == FREESTICK_ERROR_INVALID_ARGUMENT);
    FS_CHECK(freestick_read_events(fixture.context, NULL, 1, sizeof(freestick_event), &count) == FREESTICK_ERROR_INVALID_ARGUMENT);
    FS_CHECK(std::strlen(freestick_last_error(fixture.context)) > 0);
    FS_CHECK(freestick_update(fixture.context) == FREESTICK_OK);
    FS_CHECK(std::strlen(freestick_last_error(fixture.context)) == 0);
    freestick_event event;
    FS_CHECK(freestick_read_events(fixture.context, &event, 1, sizeof(event) - 4, &count) == FREESTICK_ERROR_INVALID_ARGUMENT);
    FS_CHECK(freestick_get_device_ids(fixture.context, NULL, 0, &count) == FREESTICK_OK && count == 0);
    freestick_device_info info;
    info.struct_size = sizeof(info);
    FS_CHECK(freestick_get_device_info(fixture.context, 4242, &info) == FREESTICK_ERROR_NOT_FOUND);
    FS_CHECK(freestick_rumble(fixture.context, 4242) == FREESTICK_ERROR_NOT_FOUND);
    FS_CHECK(freestick_last_error(NULL)[0] == 0);
}

FS_TEST(c_owner_thread_only)
{
    Fixture fixture;
    freestick_status fromOther = FREESTICK_OK;
    std::thread other([&]() { fromOther = freestick_update(fixture.context); });
    other.join();
    FS_CHECK(fromOther == FREESTICK_ERROR_WRONG_THREAD);
    std::thread destroyer([&]() { freestick_destroy(fixture.context); });  // ignored
    destroyer.join();
    FS_CHECK(freestick_update(fixture.context) == FREESTICK_OK);
}

FS_TEST(c_wait)
{
    Fixture fixture;
    uint32_t count = 99;
    FS_CHECK(freestick_wait(NULL, 0, &count) == FREESTICK_ERROR_INVALID_ARGUMENT);
    FS_CHECK(freestick_wait(fixture.context, 0, NULL) == FREESTICK_ERROR_INVALID_ARGUMENT);
    // Nothing happens: it returns after the timeout.
    const int64_t start = freestick_now_ns();
    FS_CHECK(freestick_wait(fixture.context, 30, &count) == FREESTICK_OK);
    FS_CHECK(count == 0);
    FS_CHECK(freestick_now_ns() - start >= 30 * 1000000LL);
    // Events already waiting: it returns at once and leaves them to be read.
    fixture.manager.connect(0x046d, 0xc216, f310);
    const int64_t before = freestick_now_ns();
    FS_CHECK(freestick_wait(fixture.context, 60000, &count) == FREESTICK_OK);
    FS_CHECK(count == 1);
    FS_CHECK(freestick_now_ns() - before < 30000 * 1000000LL);
    FS_CHECK(fixture.read().size() == 1);
    freestick_status status = FREESTICK_OK;
    std::thread other([&]() { status = freestick_wait(fixture.context, 0, &count); });
    other.join();
    FS_CHECK(status == FREESTICK_ERROR_WRONG_THREAD);
}

FS_TEST(c_connection_and_input_events)
{
    Fixture fixture;
    const idNumber id = fixture.manager.connect(LogitechVendorID, LogitechGamepadF310, f310);
    fixture.manager.send(id, 0x00090001, 1);
    fixture.manager.send(id, 0x00090001, 0);
    fixture.manager.send(id, 0x0009000c, 1);
    fixture.manager.send(id, 0x00010032, 255);
    fixture.manager.disconnect(id);
    std::vector<freestick_event> events = fixture.read();
    FS_CHECK(events.size() == 6);
    FS_CHECK(events[0].type == FREESTICK_EVENT_CONNECTED && events[0].device_id == id && events[0].sequence == 1);
    FS_CHECK(events[1].type == FREESTICK_EVENT_BUTTON_DOWN && events[1].input == FREESTICK_INPUT_A);
    FS_CHECK(events[1].action == FREESTICK_ACTION_PRESSED && events[1].value == 1.0f && events[1].element_id == 0x00090001);
    FS_CHECK(events[2].type == FREESTICK_EVENT_BUTTON_UP && events[2].action == FREESTICK_ACTION_RELEASED);
    FS_CHECK(events[2].value == 0.0f && events[2].previous_value == 1.0f);
    FS_CHECK(events[3].input == FREESTICK_INPUT_DPAD_UP);
    FS_CHECK(events[4].type == FREESTICK_EVENT_MOVE && events[4].input == FREESTICK_INPUT_LEFT_TRIGGER);
    FS_CHECK(events[4].value == 1.0f);
    FS_CHECK(events[5].type == FREESTICK_EVENT_DISCONNECTED && events[5].sequence == 6);
    FS_CHECK(events[1].observed_ns >= events[0].observed_ns && events[0].observed_ns <= freestick_now_ns());
    FS_CHECK(events[1].source_time == FREESTICK_TIME_UNAVAILABLE);
    FS_CHECK(fixture.read().empty());
}

FS_TEST(c_values)
{
    // Buttons and triggers are 0 to 1, whatever range the element has.
    Fixture fixture;
    const idNumber id = fixture.manager.connect(LogitechVendorID, LogitechGamepadF310, f310);
    const idNumber hat = fixture.manager.connect(UnknownVendor, UnknownProduct, {{HatElement, 0, 7}, {ButtonElement1, 0, 1}});
    fixture.manager.addMapping(UnknownVendor, UnknownProduct, HatElement, 0, 0, DPadUp, FSInputPressed);
    fixture.manager.addMapping(UnknownVendor, UnknownProduct, HatElement, 2, 2, DPadRight, FSInputPressed);
    fixture.read();
    fixture.manager.send(id, 0x00010032, 255);
    fixture.manager.send(id, 0x00010032, 0);
    fixture.manager.send(hat, HatElement, 0);
    fixture.manager.send(hat, HatElement, 2);
    fixture.manager.send(hat, ButtonElement1, 1); // no mapping
    fixture.manager.send(hat, ButtonElement1, 0);
    std::vector<freestick_event> events = fixture.read();
    const float expected[] = {1, 0, 1, 1, 1, 0};
    FS_CHECK(events.size() == 6);
    for (size_t index = 0; index < events.size(); ++index)
        FS_CHECK(events[index].value == expected[index]);
    FS_CHECK(events[1].input == FREESTICK_INPUT_LEFT_TRIGGER && events[1].previous_value == 1.0f);
    FS_CHECK(events[2].input == FREESTICK_INPUT_DPAD_UP && events[3].input == FREESTICK_INPUT_DPAD_RIGHT);
    FS_CHECK(events[5].type == FREESTICK_EVENT_UNKNOWN_INPUT);
}

namespace
{
    // A controller of an API whose buttons report how hard they are pressed
    // and whose triggers are 0 to 1, as Apple Game Controller.
    class PressureManager : public TestManager
    {
        class Joystick : public TestJoystick
        {
        public:
            explicit Joystick(idNumber id) : TestJoystick(id, UnknownVendor, UnknownProduct, true, true) {}
            void describe(FSDeviceCapabilities & capabilities) const override
            {
                TestJoystick::describe(capabilities);
                capabilities.api = FSInputAPIGameController;
            }
        };
    public:
        idNumber plug()
        {
            const idNumber id = getNextID();
            addDevice(new Joystick(id));
            return id;
        }
        void report(idNumber id, FSDeviceInput input, FSEventAction action, float value)
        {
            inputOnDeviceChangedWithNormilzedValues((FS_isTrigger(input)) ? FS_TRIGGER_EVENT : FS_BUTTON_EVENT, action,
                                                    input, id, 1, value, value);
        }
    };
}

FS_TEST(c_button_pressure)
{
    PressureManager manager;
    manager.init();
    freestick_options options = {sizeof(freestick_options), FREESTICK_C_VERSION, 0, 0, 0};
    freestick_context * context = NULL;
    FS_CHECK(freestick_c::createWithManager(&options, &manager, &context) == FREESTICK_OK);
    const idNumber id = manager.plug();
    struct Step { FSEventAction action; float value; uint32_t type, eventAction, stateAction; } steps[] = {
        // Touched before Apple counts it as pressed: the core then never sends FSInputPressed.
        {FSInputRest, 0.1f, FREESTICK_EVENT_MOVE, FREESTICK_ACTION_CHANGED, FREESTICK_ACTION_RELEASED},
        {FSInputChanged, 0.5f, FREESTICK_EVENT_BUTTON_DOWN, FREESTICK_ACTION_PRESSED, FREESTICK_ACTION_PRESSED},
        {FSInputChanged, 0.75f, FREESTICK_EVENT_MOVE, FREESTICK_ACTION_CHANGED, FREESTICK_ACTION_PRESSED},
        {FSInputChanged, 0.75f, 0, 0, FREESTICK_ACTION_PRESSED},
        {FSInputChanged, 1.0f, FREESTICK_EVENT_MOVE, FREESTICK_ACTION_CHANGED, FREESTICK_ACTION_PRESSED},
        {FSInputRest, 0.0f, FREESTICK_EVENT_BUTTON_UP, FREESTICK_ACTION_RELEASED, FREESTICK_ACTION_RELEASED},
        {FSInputPressed, 0.25f, FREESTICK_EVENT_BUTTON_DOWN, FREESTICK_ACTION_PRESSED, FREESTICK_ACTION_PRESSED},
        {FSInputRest, 0.0f, FREESTICK_EVENT_BUTTON_UP, FREESTICK_ACTION_RELEASED, FREESTICK_ACTION_RELEASED}};
    freestick_event events[8];
    uint32_t count = 0;
    FS_CHECK(freestick_read_events(context, events, 8, sizeof(events[0]), &count) == FREESTICK_OK && count == 1);
    float before = 0;
    for (const Step & step : steps)
    {
        manager.report(id, ButtonA, step.action, step.value);
        FS_CHECK(freestick_read_events(context, events, 8, sizeof(events[0]), &count) == FREESTICK_OK);
        FS_CHECK(count == (step.type != 0 ? 1u : 0u));
        if (count == 1)
            FS_CHECK(events[0].type == step.type && events[0].action == step.eventAction &&
                     events[0].value == step.value && events[0].previous_value == before);
        before = step.value;
        freestick_input_state states[8];
        FS_CHECK(freestick_get_input_states(context, id, states, 8, sizeof(states[0]), &count) == FREESTICK_OK && count >= 1);
        FS_CHECK(states[0].input == FREESTICK_INPUT_A && states[0].action == step.stateAction && states[0].value == step.value);
    }
    manager.report(id, Trigger1, FSInputChanged, 0.25f);
    FS_CHECK(freestick_read_events(context, events, 8, sizeof(events[0]), &count) == FREESTICK_OK && count == 1);
    FS_CHECK(events[0].type == FREESTICK_EVENT_MOVE && events[0].value == 0.25f);
    freestick_destroy(context);
}

FS_TEST(c_contexts_one_after_another)
{
    // A context destroyed before another listens to the same manager must
    // not take the new context's input events with it.
    TestManager manager;
    manager.init();
    freestick_options options;
    std::memset(&options, 0, sizeof(options));
    options.struct_size = sizeof(options);
    options.api_version = FREESTICK_C_VERSION;
    freestick_context * first = NULL;
    FS_CHECK(freestick_c::createWithManager(&options, &manager, &first) == FREESTICK_OK);
    freestick_destroy(first);
    freestick_context * second = NULL;
    FS_CHECK(freestick_c::createWithManager(&options, &manager, &second) == FREESTICK_OK);
    const idNumber id = manager.connect(LogitechVendorID, LogitechGamepadF310, f310);
    manager.send(id, 0x00090001, 1);
    std::vector<freestick_event> events(8);
    uint32_t count = 0;
    FS_CHECK(freestick_read_events(second, events.data(), 8, sizeof(freestick_event), &count) == FREESTICK_OK);
    FS_CHECK(count == 2);
    FS_CHECK(events[1].type == FREESTICK_EVENT_BUTTON_DOWN && events[1].input == FREESTICK_INPUT_A);
    freestick_destroy(second);
}

FS_TEST(c_destroy_all)
{
    TestManager manager;
    manager.init();
    freestick_options options;
    std::memset(&options, 0, sizeof(options));
    options.struct_size = sizeof(options);
    options.api_version = FREESTICK_C_VERSION;
    freestick_context * contexts[3] = {NULL, NULL, NULL};
    for (freestick_context *& context : contexts)
        FS_CHECK(freestick_c::createWithManager(&options, &manager, &context) == FREESTICK_OK);
    freestick_destroy(contexts[1]);              // one from the middle of the list
    FS_CHECK(freestick_destroy_all() == 2);
    FS_CHECK(freestick_destroy_all() == 0);
    // A context made afterwards works and is destroyed by the next call.
    freestick_context * next = NULL;
    FS_CHECK(freestick_c::createWithManager(&options, &manager, &next) == FREESTICK_OK);
    const idNumber id = manager.connect(LogitechVendorID, LogitechGamepadF310, f310);
    manager.send(id, 0x00090001, 1);
    std::vector<freestick_event> events(8);
    uint32_t count = 0;
    FS_CHECK(freestick_read_events(next, events.data(), 8, sizeof(freestick_event), &count) == FREESTICK_OK);
    FS_CHECK(count == 2);
    FS_CHECK(freestick_destroy_all() == 1);
}

FS_TEST(c_destroy_all_this_thread_only)
{
    TestManager manager;
    manager.init();
    freestick_options options;
    std::memset(&options, 0, sizeof(options));
    options.struct_size = sizeof(options);
    options.api_version = FREESTICK_C_VERSION;
    freestick_context * mine = NULL;
    FS_CHECK(freestick_c::createWithManager(&options, &manager, &mine) == FREESTICK_OK);
    uint32_t otherThread = 99;
    std::thread([&] {
        freestick_context * theirs = NULL;
        if (freestick_c::createWithManager(&options, &manager, &theirs) == FREESTICK_OK)
            otherThread = freestick_destroy_all();  // its own context only
    }).join();
    FS_CHECK(otherThread == 1);
    FS_CHECK(freestick_destroy_all() == 1);
}

namespace
{
    std::vector<freestick_input_state> inputStates(freestick_context * context, uint32_t id)
    {
        uint32_t count = 0;
        freestick_status status = freestick_get_input_states(context, id, NULL, 0, sizeof(freestick_input_state), &count);
        FS_CHECK(status == FREESTICK_OK || status == FREESTICK_ERROR_BUFFER_TOO_SMALL);
        std::vector<freestick_input_state> states(count);
        FS_CHECK(freestick_get_input_states(context, id, states.data(), count, sizeof(freestick_input_state), &count) ==
                 FREESTICK_OK);
        return states;
    }

    const freestick_input_state * stateOf(const std::vector<freestick_input_state> & states, int32_t input)
    {
        for (const freestick_input_state & state : states)
            if (state.input == input)
                return &state;
        return NULL;
    }

    uint32_t connectionOf(freestick_context * context, uint32_t id)
    {
        freestick_device_info info;
        std::memset(&info, 0, sizeof(info));
        info.struct_size = sizeof(info);
        if (freestick_get_device_info(context, id, &info) != FREESTICK_OK)
            return 0;
        return info.connection;
    }
}

FS_TEST(c_connection_numbers)
{
    Fixture fixture;
    const idNumber first = fixture.manager.connect(LogitechVendorID, LogitechGamepadF310, f310);
    FS_CHECK(connectionOf(fixture.context, first) == 1);
    fixture.manager.send(first, 0x00090001, 1);
    fixture.manager.disconnect(first);
    const idNumber second = fixture.manager.connect(LogitechVendorID, LogitechGamepadF310, f310);
    FS_CHECK(connectionOf(fixture.context, first) == 0); // gone
    FS_CHECK(connectionOf(fixture.context, second) == 2);
    std::vector<freestick_event> events = fixture.read();
    FS_CHECK(events.size() == 4);
    FS_CHECK(events[0].type == FREESTICK_EVENT_CONNECTED && events[0].connection == 1);
    FS_CHECK(events[1].type == FREESTICK_EVENT_BUTTON_DOWN && events[1].connection == 1);
    FS_CHECK(events[2].type == FREESTICK_EVENT_DISCONNECTED && events[2].connection == 1);
    FS_CHECK(events[3].type == FREESTICK_EVENT_CONNECTED && events[3].connection == 2);
    // An older caller's smaller struct still works.
    freestick_device_info info;
    std::memset(&info, 0xff, sizeof(info));
    info.struct_size = 84;
    FS_CHECK(freestick_get_device_info(fixture.context, second, &info) == FREESTICK_OK);
    FS_CHECK(info.connection == 0xffffffffu && info.device_id == second);
}

FS_TEST(c_connection_before_the_context)
{
    TestManager manager;
    manager.init();
    const idNumber id = manager.connect(LogitechVendorID, LogitechGamepadF310, f310);
    freestick_context * context = NULL;
    FS_CHECK(freestick_c::createWithManager(NULL, &manager, &context) == FREESTICK_OK);
    FS_CHECK(connectionOf(context, id) == 1);
    std::vector<freestick_input_state> states = inputStates(context, id);
    FS_CHECK(!states.empty());
    for (const freestick_input_state & state : states)
        FS_CHECK(state.sequence == 0); // not reported since this context saw it
    manager.send(id, 0x00090001, 1);
    std::vector<freestick_event> events(8);
    uint32_t count = 0;
    FS_CHECK(freestick_read_events(context, events.data(), 8, sizeof(freestick_event), &count) == FREESTICK_OK);
    // The manager announces the controller to the new listener first.
    FS_CHECK(count == 2 && events[0].type == FREESTICK_EVENT_CONNECTED && events[0].connection == 1);
    FS_CHECK(events[1].type == FREESTICK_EVENT_BUTTON_DOWN && events[1].connection == 1);
    freestick_destroy(context);
}

FS_TEST(c_input_states)
{
    Fixture fixture;
    const idNumber id = fixture.manager.connect(LogitechVendorID, LogitechGamepadF310, f310);
    std::vector<freestick_input_state> states = inputStates(fixture.context, id);
    uint32_t inputCount = 0;
    freestick_get_device_inputs(fixture.context, id, NULL, 0, &inputCount);
    FS_CHECK(states.size() == inputCount && inputCount > 0);
    for (size_t index = 1; index < states.size(); ++index)
        FS_CHECK(states[index - 1].input < states[index].input);
    FS_CHECK(stateOf(states, FREESTICK_INPUT_A) != NULL && stateOf(states, FREESTICK_INPUT_A)->sequence == 0);
    fixture.manager.send(id, 0x00090001, 1);
    fixture.manager.send(id, 0x00010032, 255);
    fixture.manager.send(id, 0x00090001, 0);
    std::vector<freestick_event> events = fixture.read();
    states = inputStates(fixture.context, id);
    // Each input's state is its last event.
    int inputEvents = 0;
    for (size_t index = 0; index < events.size(); ++index)
    {
        const freestick_event & event = events[index];
        if (event.type == FREESTICK_EVENT_CONNECTED)
            continue;
        ++inputEvents;
        bool later = false;
        for (size_t next = index + 1; next < events.size(); ++next)
            later = later || events[next].input == event.input;
        if (later)
            continue;
        const freestick_input_state * state = stateOf(states, event.input);
        FS_CHECK(state != NULL);
        FS_CHECK(state->sequence == event.sequence && state->observed_ns == event.observed_ns);
        FS_CHECK(state->action == event.action && state->value == event.value && state->element_id == event.element_id);
    }
    FS_CHECK(inputEvents >= 2);
    FS_CHECK(stateOf(states, FREESTICK_INPUT_A)->action == FREESTICK_ACTION_RELEASED);
    // Buffer too small: the count needed is still returned.
    freestick_input_state one;
    uint32_t count = 0;
    FS_CHECK(freestick_get_input_states(fixture.context, id, &one, 1, sizeof(one), &count) ==
             FREESTICK_ERROR_BUFFER_TOO_SMALL);
    FS_CHECK(count == states.size() && one.input == states[0].input);
    FS_CHECK(freestick_get_input_states(fixture.context, id, &one, 1, sizeof(one) - 1, &count) ==
             FREESTICK_ERROR_INVALID_ARGUMENT);
    FS_CHECK(freestick_get_input_states(fixture.context, 999, &one, 1, sizeof(one), &count) == FREESTICK_ERROR_NOT_FOUND);
}

FS_TEST(c_input_states_after_overflow)
{
    Fixture fixture(2);
    const idNumber id = fixture.manager.connect(LogitechVendorID, LogitechGamepadF310, f310);
    fixture.manager.send(id, 0x00090001, 1);
    fixture.manager.send(id, 0x00090001, 0);
    fixture.manager.send(id, 0x00090001, 1); // lost
    std::vector<freestick_event> events = fixture.read();
    FS_CHECK(events.size() == 3 && events[2].type == FREESTICK_EVENT_OVERFLOW && events[2].lost_count == 2);
    const std::vector<freestick_input_state> states = inputStates(fixture.context, id);
    const freestick_input_state * a = stateOf(states, FREESTICK_INPUT_A);
    FS_CHECK(a != NULL && a->action == FREESTICK_ACTION_PRESSED && a->sequence == events[2].sequence);
}

FS_TEST(c_unknown_input_and_source_time)
{
    Fixture fixture;
    const idNumber id = fixture.manager.connect(UnknownVendor, UnknownProduct, {{ButtonElement1, 0, 1}});
    FSTimestamp time;
    time.nanoseconds = 5000;
    time.resolutionNanoseconds = 10;
    time.source = FSTimestampOSEvent;
    time.domain = FSClockBrowserPerformance;
    fixture.manager.setSourceTimestamp(time);
    fixture.manager.send(id, ButtonElement1, 1);
    fixture.manager.setSourceTimestamp(FSTimestamp());
    std::vector<freestick_event> events = fixture.read();
    FS_CHECK(events.size() == 2);
    FS_CHECK(events[1].type == FREESTICK_EVENT_UNKNOWN_INPUT && events[1].input == FREESTICK_INPUT_UNKNOWN_BUTTON);
    FS_CHECK(events[1].source_time == FREESTICK_TIME_OS_EVENT && events[1].source_time_ns == 5000);
    FS_CHECK(events[1].source_clock == FREESTICK_CLOCK_BROWSER_PERFORMANCE && events[1].source_resolution_ns == 10);
}

FS_TEST(c_raw_input_events)
{
    Fixture fixture;
    const idNumber id = fixture.manager.connect(UnknownVendor, UnknownProduct, {{VendorElement, 0, 1000}});
    fixture.manager.send(id, VendorElement, 10);
    std::vector<freestick_event> events = fixture.read();
    FS_CHECK(events.size() == 2);  // connect, unknown input: raw input is off
    FS_CHECK(freestick_set_raw_input(fixture.context, 1) == FREESTICK_OK);
    FS_CHECK(freestick_set_raw_input(fixture.context, 1) == FREESTICK_OK);
    fixture.manager.send(id, VendorElement, 734);
    events = fixture.read();
    FS_CHECK(events.size() == 2);
    FS_CHECK(events[0].type == FREESTICK_EVENT_RAW_INPUT && events[0].raw_value == 734);
    FS_CHECK(events[0].raw_minimum == 0 && events[0].raw_maximum == 1000);
    FS_CHECK(events[0].raw_value_source == FREESTICK_SOURCE_DEVICE && events[0].element_id == VendorElement);
    FS_CHECK(freestick_set_raw_input(fixture.context, 0) == FREESTICK_OK);
    fixture.manager.send(id, VendorElement, 735);
    FS_CHECK(fixture.read().size() == 1);
}

FS_TEST(c_overflow_reports_lost_events)
{
    Fixture fixture(3);
    const idNumber id = fixture.manager.connect(UnknownVendor, UnknownProduct, {{ButtonElement1, 0, 1}});
    for (int index = 0; index < 5; ++index)
        fixture.manager.send(id, ButtonElement1, index % 2 == 0 ? 1 : 0);
    // Queue: connect + 2 inputs; 3 inputs lost.
    std::vector<freestick_event> events = fixture.read(2);
    FS_CHECK(events.size() == 2);
    fixture.manager.send(id, ButtonElement1, 1);   // still lost: the overflow is not reported yet
    events = fixture.read();
    FS_CHECK(events.size() == 2);
    FS_CHECK(events[1].type == FREESTICK_EVENT_OVERFLOW && events[1].lost_count == 4);
    FS_CHECK(events[1].sequence == 7);
    fixture.manager.send(id, ButtonElement1, 0);
    events = fixture.read();
    FS_CHECK(events.size() == 1 && events[0].sequence == 8);
}

FS_TEST(c_device_queries)
{
    Fixture fixture;
    const idNumber first = fixture.manager.connect(LogitechVendorID, LogitechGamepadF310, f310);
    const idNumber second = fixture.manager.connect(UnknownVendor, UnknownProduct, {{HatElement, 0, 7}});
    uint32_t ids[1] = {0};
    uint32_t count = 0;
    FS_CHECK(freestick_get_device_ids(fixture.context, ids, 1, &count) == FREESTICK_ERROR_BUFFER_TOO_SMALL);
    FS_CHECK(count == 2 && ids[0] == first);

    freestick_device_info info;
    std::memset(&info, 0xff, sizeof(info));
    info.struct_size = sizeof(info);
    FS_CHECK(freestick_get_device_info(fixture.context, first, &info) == FREESTICK_OK);
    FS_CHECK(info.device_id == first && info.vendor_id == LogitechVendorID && info.product_id == LogitechGamepadF310);
    FS_CHECK(info.vendor_id_source == FREESTICK_SOURCE_DEVICE && info.mapping_source == FREESTICK_MAPPING_BUILT_IN);
    FS_CHECK(info.element_count == 4 && info.button_count == 2 && info.axis_count == 2);
    FS_CHECK(info.raw_value_source == FREESTICK_SOURCE_DEVICE && info.force_feedback == 0 && info.vibration == 0);
    FS_CHECK(info.input_count == 4);

    // A caller built with a shorter struct gets only what it knows.
    unsigned char shorter[16];
    std::memset(shorter, 0xee, sizeof(shorter));
    reinterpret_cast<freestick_device_info *>(shorter)->struct_size = 12;
    FS_CHECK(freestick_get_device_info(fixture.context, first, reinterpret_cast<freestick_device_info *>(shorter)) == FREESTICK_OK);
    FS_CHECK(shorter[12] == 0xee && reinterpret_cast<freestick_device_info *>(shorter)->api == FREESTICK_API_UNKNOWN);

    int32_t inputs[8];
    FS_CHECK(freestick_get_device_inputs(fixture.context, first, inputs, 8, &count) == FREESTICK_OK && count == 4);
    FS_CHECK(inputs[0] == FREESTICK_INPUT_A && inputs[1] == FREESTICK_INPUT_DPAD_UP);
    FS_CHECK(inputs[2] == FREESTICK_INPUT_LEFT_X && inputs[3] == FREESTICK_INPUT_LEFT_TRIGGER);

    char name[64];
    uint32_t length = 0;
    FS_CHECK(freestick_get_device_name(fixture.context, first, FREESTICK_NAME_VENDOR, name, sizeof(name), &length) == FREESTICK_OK);
    FS_CHECK(length > 0 && std::strlen(name) == length);
    FS_CHECK(freestick_get_device_name(fixture.context, first, FREESTICK_NAME_VENDOR, name, 1, &length) == FREESTICK_ERROR_BUFFER_TOO_SMALL);
    FS_CHECK(freestick_get_device_name(fixture.context, second, FREESTICK_NAME_VENDOR, name, sizeof(name), &length) == FREESTICK_OK);
    FS_CHECK(length == 0 && name[0] == 0);
    FS_CHECK(freestick_get_device_name(fixture.context, second, 7, name, sizeof(name), &length) == FREESTICK_ERROR_INVALID_ARGUMENT);

    freestick_element_info elements[4];
    FS_CHECK(freestick_get_elements(fixture.context, first, elements, 4, sizeof(freestick_element_info), &count) == FREESTICK_OK);
    FS_CHECK(count == 4);
    FS_CHECK(elements[0].element_id == 0x00010030 && elements[0].kind == FREESTICK_ELEMENT_AXIS);
    FS_CHECK(elements[0].minimum == -32768 && elements[0].maximum == 32767 && elements[0].range_source == FREESTICK_SOURCE_DEVICE);
    FS_CHECK(elements[0].usage_page == 1 && elements[0].usage == 0x30 && elements[0].usage_source == FREESTICK_SOURCE_DEVICE);
    FS_CHECK(elements[0].input_count == 1 && elements[0].inputs[0] == FREESTICK_INPUT_LEFT_X);
    FS_CHECK(elements[0].mapping_source == FREESTICK_MAPPING_BUILT_IN && elements[0].has_reported_value == 0);
    FS_CHECK(freestick_get_elements(fixture.context, second, elements, 4, sizeof(freestick_element_info), &count) == FREESTICK_OK);
    FS_CHECK(count == 1 && elements[0].kind == FREESTICK_ELEMENT_HAT && elements[0].input_count == 4);
    FS_CHECK(elements[0].mapping_source == FREESTICK_MAPPING_AUTOMATIC);
}

FS_TEST(c_mappings)
{
    Fixture fixture;
    const idNumber id = fixture.manager.connect(UnknownVendor, UnknownProduct, {{ButtonElement1, 0, 1}, {HatElement, 0, 8}});
    uint32_t source = 99;
    FS_CHECK(freestick_get_mapping_source(fixture.context, UnknownVendor, UnknownProduct, &source) == FREESTICK_OK);
    FS_CHECK(source == FREESTICK_MAPPING_NONE);
    FS_CHECK(freestick_add_button_mapping(fixture.context, UnknownVendor, UnknownProduct, ButtonElement1, FREESTICK_INPUT_B) == FREESTICK_OK);
    FS_CHECK(freestick_add_range_mapping(fixture.context, UnknownVendor, UnknownProduct, HatElement, 0, 0, FREESTICK_INPUT_DPAD_UP, FREESTICK_ACTION_PRESSED) == FREESTICK_OK);
    FS_CHECK(freestick_add_range_mapping(fixture.context, UnknownVendor, UnknownProduct, HatElement, 8, 8, FREESTICK_INPUT_LAST_VALUE_UP, FREESTICK_ACTION_RELEASED) == FREESTICK_OK);
    FS_CHECK(freestick_get_mapping_source(fixture.context, UnknownVendor, UnknownProduct, &source) == FREESTICK_OK);
    FS_CHECK(source == FREESTICK_MAPPING_APPLICATION);
    fixture.read();
    fixture.manager.send(id, ButtonElement1, 1);
    fixture.manager.send(id, HatElement, 0);
    fixture.manager.send(id, HatElement, 8);
    std::vector<freestick_event> events = fixture.read();
    FS_CHECK(events.size() == 3);
    FS_CHECK(events[0].input == FREESTICK_INPUT_B);
    FS_CHECK(events[1].type == FREESTICK_EVENT_BUTTON_DOWN && events[1].input == FREESTICK_INPUT_DPAD_UP);
    FS_CHECK(events[2].type == FREESTICK_EVENT_BUTTON_UP && events[2].input == FREESTICK_INPUT_DPAD_UP);

    FS_CHECK(freestick_add_button_mapping(fixture.context, UnknownVendor, UnknownProduct, ButtonElement1, 9999) == FREESTICK_ERROR_INVALID_ARGUMENT);
    FS_CHECK(freestick_add_button_mapping(fixture.context, UnknownVendor, UnknownProduct, ButtonElement1, FREESTICK_INPUT_LAST_VALUE_UP) == FREESTICK_ERROR_INVALID_ARGUMENT);
    FS_CHECK(freestick_add_range_mapping(fixture.context, UnknownVendor, UnknownProduct, HatElement, 5, 1, FREESTICK_INPUT_DPAD_UP, FREESTICK_ACTION_PRESSED) == FREESTICK_ERROR_INVALID_ARGUMENT);
    FS_CHECK(freestick_remove_mappings(fixture.context, UnknownVendor, UnknownProduct) == FREESTICK_OK);
    FS_CHECK(freestick_get_mapping_source(fixture.context, UnknownVendor, UnknownProduct, &source) == FREESTICK_OK);
    FS_CHECK(source == FREESTICK_MAPPING_NONE);
}

FS_TEST(c_community_mappings)
{
    const char * const list = "03000000f5f500000101000000010000,Pad,a:b0,leftx:a0,lefty:a1,platform:Mac OS X,\n";
    const uint32_t length = static_cast<uint32_t>(std::strlen(list));
    const std::vector<ElementSpec> pad = {{ButtonElement1, 0, 1}, {HatElement, 0, 7}, {XAxisElement, 0, 255}, {0x00010031, 0, 255}};
    Fixture fixture;
    const idNumber id = fixture.manager.connect(UnknownVendor, UnknownProduct, pad);
    uint32_t source = 99, count = 99;
    // Not in the bundled list: what is clear from the controller itself.
    FS_CHECK(freestick_get_mapping_source(fixture.context, UnknownVendor, UnknownProduct, &source) == FREESTICK_OK);
    FS_CHECK(source == FREESTICK_MAPPING_AUTOMATIC);
    FS_CHECK(freestick_load_community_mappings(fixture.context, "nothing", 7, &count) == FREESTICK_ERROR_INVALID_ARGUMENT);
    FS_CHECK(count == 0 && std::strlen(freestick_last_error(fixture.context)) > 0);
    FS_CHECK(freestick_load_community_mappings(fixture.context, NULL, 0, &count) == FREESTICK_ERROR_INVALID_ARGUMENT);
    FS_CHECK(freestick_load_community_mappings(fixture.context, list, length, NULL) == FREESTICK_ERROR_INVALID_ARGUMENT);
    FS_CHECK(freestick_load_community_mappings(NULL, list, length, &count) == FREESTICK_ERROR_INVALID_ARGUMENT);
    FS_CHECK(freestick_load_community_mappings(fixture.context, list, length, &count) == FREESTICK_OK && count == 1);
    freestick_device_info info;
    info.struct_size = sizeof(info);
    FS_CHECK(freestick_get_device_info(fixture.context, id, &info) == FREESTICK_OK);
    FS_CHECK(info.mapping_source == FREESTICK_MAPPING_COMMUNITY);
    fixture.read();
    fixture.manager.send(id, ButtonElement1, 1);
    FS_CHECK(fixture.read()[0].input == FREESTICK_INPUT_A);
}

FS_TEST(c_fallbacks_turned_off)
{
    TestManager manager;
    manager.init();
    manager.connect(UnknownVendor, UnknownProduct, {{HatElement, 0, 7}});
    freestick_options options;
    std::memset(&options, 0, sizeof(options));
    options.struct_size = sizeof(options);
    options.api_version = FREESTICK_C_VERSION;
    options.disabled_fallbacks = FREESTICK_FALLBACK_COMMUNITY | FREESTICK_FALLBACK_AUTOMATIC;
    freestick_context * context = NULL;
    uint32_t source = 99;
    FS_CHECK(freestick_c::createWithManager(&options, &manager, &context) == FREESTICK_OK);
    FS_CHECK(freestick_get_mapping_source(context, UnknownVendor, UnknownProduct, &source) == FREESTICK_OK);
    FS_CHECK(source == FREESTICK_MAPPING_NONE);
    freestick_destroy(context);
    // A caller with the shorter options from before the field: the default.
    options.struct_size = sizeof(uint32_t) * 4;
    FS_CHECK(freestick_c::createWithManager(&options, &manager, &context) == FREESTICK_OK);
    FS_CHECK(freestick_get_mapping_source(context, UnknownVendor, UnknownProduct, &source) == FREESTICK_OK);
    FS_CHECK(source == FREESTICK_MAPPING_AUTOMATIC);
    freestick_destroy(context);
}

FS_TEST(c_element_labels)
{
    char text[16];
    uint32_t length = 99;
    FS_CHECK(freestick_element_label(0x09, 3, text, sizeof(text), &length) == FREESTICK_OK);
    FS_CHECK(length == 8 && std::strcmp(text, "Button 3") == 0);
    FS_CHECK(freestick_element_label(0x01, 0x39, text, sizeof(text), &length) == FREESTICK_OK);
    FS_CHECK(std::strcmp(text, "Hat switch") == 0);
    FS_CHECK(freestick_element_label(0xff00, 1, text, sizeof(text), &length) == FREESTICK_OK && length == 0 && text[0] == 0);
    FS_CHECK(freestick_element_label(0x10009, 3, text, sizeof(text), &length) == FREESTICK_OK && length == 0);
    FS_CHECK(freestick_element_label(0x09, 3, text, 8, &length) == FREESTICK_ERROR_BUFFER_TOO_SMALL && length == 8);
    FS_CHECK(freestick_element_label(0x09, 3, NULL, 0, &length) == FREESTICK_ERROR_BUFFER_TOO_SMALL);
    FS_CHECK(freestick_element_label(0x09, 3, NULL, 8, &length) == FREESTICK_ERROR_INVALID_ARGUMENT);
    FS_CHECK(freestick_element_label(0x09, 3, text, 8, NULL) == FREESTICK_ERROR_INVALID_ARGUMENT);
}

FS_TEST(c_rumble_on_a_controller_without_motors)
{
    Fixture fixture;
    const idNumber id = fixture.manager.connect(UnknownVendor, UnknownProduct, {{ButtonElement1, 0, 1}});
    FS_CHECK(freestick_rumble(fixture.context, id) == FREESTICK_OK);   // the default pattern: nothing to play
    FS_CHECK(freestick_vibrate(fixture.context, id, 0.5f, 0.5f, 100) == FREESTICK_ERROR_UNSUPPORTED);
    FS_CHECK(freestick_vibrate(fixture.context, id, 1.5f, 0.5f, 100) == FREESTICK_ERROR_INVALID_ARGUMENT);
    FS_CHECK(freestick_vibrate(fixture.context, id, 0.5f, 0.5f, 0) == FREESTICK_ERROR_INVALID_ARGUMENT);
    FS_CHECK(freestick_stop_vibration(fixture.context, id) == FREESTICK_OK);
}

FS_TEST(c_input_codes_are_stable)
{
    // Every FreeStick input the API can report has a code, and codes round-trip.
    for (int input = XAxis; input <= ButtonMisc1; ++input)
    {
        const FSDeviceInput core = static_cast<FSDeviceInput>(input);
        if (core == LastAxis || core == LastDPad || core == LastButton || core == LastTrigger ||
            core == AllInputs || core == LastInput)
            continue;
        const int32_t code = freestick_c::cInput(core);
        FS_CHECK(code != FREESTICK_INPUT_NONE);
        FSDeviceInput back;
        FS_CHECK(freestick_c::coreInput(code, back) && back == core);
    }
    FS_CHECK(freestick_c::cInput(ButtonA) == 1 && freestick_c::cInput(Trigger2) == 81);
}

int main()
{
    int failed = 0;
    for (const TestCase & test : tests())
    {
        try
        {
            test.function();
            std::cout << "PASS " << test.name << "\n";
        }
        catch (const std::exception & error)
        {
            ++failed;
            std::cout << "FAIL " << test.name << ": " << error.what() << "\n";
        }
    }
    std::cout << tests().size() - failed << " of " << tests().size() << " tests passed\n";
    return failed == 0 ? 0 : 1;
}
