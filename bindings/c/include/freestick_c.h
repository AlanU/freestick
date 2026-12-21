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
/*
 * FreeStick C API: FreeStick for C and for languages that call C (through
 * FFI, P/Invoke, ctypes, WebAssembly and so on).
 *
 * Model. A context owns one FreeStick device manager for the platform. Call
 * freestick_update() regularly (for example once per frame); it reads new
 * input and queues events, which freestick_read_events() returns in order.
 * Controllers, their elements and their capabilities can be queried at any
 * time.
 *
 * Threading. A context belongs to the thread that created it (its owner
 * thread); every call with that context must come from that thread, and
 * calls from another thread return FREESTICK_ERROR_WRONG_THREAD. There are no
 * callbacks into the caller and no locks. On Apple platforms and Android,
 * create the context on the main thread.
 *
 * Memory. Nothing returned points into FreeStick: the caller provides every
 * buffer, and the API copies into it. Strings are UTF-8, copied with a
 * terminating NUL when they fit. No C++ exception or type crosses this
 * interface.
 *
 * Compatibility. Structs the caller passes alone begin with struct_size,
 * which the caller sets to sizeof(the struct); arrays of structs take the
 * size of one struct as a parameter. Later versions only add fields at the
 * end, and fill only the bytes the caller's size covers. Enumerations only
 * gain values: treat unknown values as unknown.
 */
#ifndef FREESTICK_C_H
#define FREESTICK_C_H

#include <stdint.h>

/* FREESTICK_C_KEEP (when building the library): keep and export every
 * function even where nothing calls it, for languages that look functions
 * up by name at run time when the library is linked into an executable. */
#if defined(FREESTICK_C_KEEP) && !defined(_WIN32)
#  define FREESTICK_C_EXPORT __attribute__((used, visibility("default")))
#elif defined(FREESTICK_C_STATIC)
#  define FREESTICK_C_EXPORT
#elif defined(_WIN32)
#  if defined(FREESTICK_C_BUILDING)
#    define FREESTICK_C_EXPORT __declspec(dllexport)
#  else
#    define FREESTICK_C_EXPORT __declspec(dllimport)
#  endif
#elif defined(__EMSCRIPTEN__)
#  define FREESTICK_C_EXPORT __attribute__((used, visibility("default")))
#else
#  define FREESTICK_C_EXPORT __attribute__((visibility("default")))
#endif

#if defined(_WIN32)
#  define FREESTICK_C_CALL __cdecl
#else
#  define FREESTICK_C_CALL
#endif

#define FREESTICK_C_FUNCTION(type) FREESTICK_C_EXPORT type FREESTICK_C_CALL

#ifdef __cplusplus
extern "C" {
#endif

/* API version of this header: major.minor.patch. The major version changes
 * only with an incompatible change; freestick_create() refuses a caller built
 * with another major version. */
#define FREESTICK_C_VERSION_MAJOR 1
#define FREESTICK_C_VERSION_MINOR 0
#define FREESTICK_C_VERSION_PATCH 0
#define FREESTICK_C_VERSION \
    ((FREESTICK_C_VERSION_MAJOR << 16) | (FREESTICK_C_VERSION_MINOR << 8) | FREESTICK_C_VERSION_PATCH)

typedef struct freestick_context freestick_context;
typedef int32_t freestick_status;

enum freestick_status_code {
    FREESTICK_OK = 0,
    FREESTICK_ERROR_INVALID_ARGUMENT = 1, /* a null pointer, a size too small, a value out of range */
    FREESTICK_ERROR_NOT_FOUND = 2,        /* no such controller (it may have disconnected) */
    FREESTICK_ERROR_BUFFER_TOO_SMALL = 3, /* the count or length needed is still returned */
    FREESTICK_ERROR_UNSUPPORTED = 4,      /* the platform or controller cannot do it */
    FREESTICK_ERROR_VERSION_MISMATCH = 5, /* built for another major version of this API */
    FREESTICK_ERROR_WRONG_THREAD = 6,     /* called from a thread other than the context's owner */
    FREESTICK_ERROR_OUT_OF_MEMORY = 7,
    FREESTICK_ERROR_INTERNAL = 8
};

/* Where a piece of information comes from. */
enum freestick_info_source {
    FREESTICK_SOURCE_UNKNOWN = 0,    /* not reported */
    FREESTICK_SOURCE_DEVICE = 1,     /* the controller itself (for example its HID descriptor or reports) */
    FREESTICK_SOURCE_PLATFORM = 2,   /* the platform API, which may process or rename it */
    FREESTICK_SOURCE_MAPPING = 3,    /* a FreeStick mapping */
    FREESTICK_SOURCE_OBSERVED = 4,   /* seen at run time */
    FREESTICK_SOURCE_SUBSTITUTE = 5  /* a stand-in value where the platform gives none */
};

/* The controller API a controller is read through. */
enum freestick_api {
    FREESTICK_API_UNKNOWN = 0,
    FREESTICK_API_IOHID = 1,
    FREESTICK_API_GAME_CONTROLLER = 2,
    FREESTICK_API_XINPUT = 3,
    FREESTICK_API_DIRECTINPUT = 4,
    FREESTICK_API_ANDROID = 5,
    FREESTICK_API_WEBHID = 6,
    FREESTICK_API_WEB_GAMEPAD = 7,
    FREESTICK_API_HIDRAW = 8,
    FREESTICK_API_EVDEV = 9
};

enum freestick_element_kind {
    FREESTICK_ELEMENT_UNKNOWN = 0,
    FREESTICK_ELEMENT_BUTTON = 1,
    FREESTICK_ELEMENT_AXIS = 2,
    FREESTICK_ELEMENT_HAT = 3,
    FREESTICK_ELEMENT_TRIGGER = 4
};

/* Where a controller's mapping comes from. */
enum freestick_mapping_source {
    FREESTICK_MAPPING_NONE = 0,        /* unmapped: elements report unknown inputs */
    FREESTICK_MAPPING_APPLICATION = 1, /* added with freestick_add_*_mapping */
    FREESTICK_MAPPING_BUILT_IN = 2,    /* FreeStick's built-in mapping */
    FREESTICK_MAPPING_PLATFORM = 3,    /* the platform's own (GameController, XInput, Android, browser standard layout) */
    FREESTICK_MAPPING_PROVIDER = 4,    /* a C++ mapping provider registered with FreeStick */
    FREESTICK_MAPPING_COMMUNITY = 5,   /* the community list (SDL_GameControllerDB); not checked by FreeStick */
    FREESTICK_MAPPING_AUTOMATIC = 6    /* from the controller's own description: only the controls it makes clear */
};

/* Mappings used when nothing else has one for a controller. Both are on
 * unless freestick_options.disabled_fallbacks turns them off. */
enum freestick_fallback {
    FREESTICK_FALLBACK_COMMUNITY = 1, /* FREESTICK_MAPPING_COMMUNITY */
    FREESTICK_FALLBACK_AUTOMATIC = 2  /* FREESTICK_MAPPING_AUTOMATIC */
};

/* Named inputs. Stable values, independent of FreeStick's C++ enumeration. */
enum freestick_input {
    FREESTICK_INPUT_NONE = 0,
    FREESTICK_INPUT_A = 1, /* bottom face button */
    FREESTICK_INPUT_B = 2, /* right face button */
    FREESTICK_INPUT_X = 3, /* left face button */
    FREESTICK_INPUT_Y = 4, /* top face button */
    FREESTICK_INPUT_LEFT_SHOULDER = 5,
    FREESTICK_INPUT_RIGHT_SHOULDER = 6,
    FREESTICK_INPUT_LEFT_SHOULDER2 = 7,  /* digital left trigger */
    FREESTICK_INPUT_RIGHT_SHOULDER2 = 8, /* digital right trigger */
    FREESTICK_INPUT_SELECT = 9,
    FREESTICK_INPUT_START = 10,
    FREESTICK_INPUT_LEFT_STICK_BUTTON = 11,
    FREESTICK_INPUT_RIGHT_STICK_BUTTON = 12,
    FREESTICK_INPUT_BUTTON12 = 13,
    FREESTICK_INPUT_BUTTON13 = 14,
    FREESTICK_INPUT_BUTTON14 = 15,
    FREESTICK_INPUT_BUTTON15 = 16,
    FREESTICK_INPUT_BUTTON16 = 17,
    FREESTICK_INPUT_CENTER = 18, /* Xbox button, PS button */
    FREESTICK_INPUT_BUTTON18 = 19,
    FREESTICK_INPUT_BUTTON19 = 20,
    FREESTICK_INPUT_BUTTON20 = 21,
    FREESTICK_INPUT_BUTTON21 = 22,
    FREESTICK_INPUT_BUTTON22 = 23,
    FREESTICK_INPUT_BUTTON23 = 24,
    FREESTICK_INPUT_BUTTON24 = 25,
    FREESTICK_INPUT_HOME = 26,
    FREESTICK_INPUT_MISC1 = 27, /* the extra button below the centre (Xbox Series Share, DualSense microphone) */
    FREESTICK_INPUT_DPAD_UP = 40,
    FREESTICK_INPUT_DPAD_DOWN = 41,
    FREESTICK_INPUT_DPAD_LEFT = 42,
    FREESTICK_INPUT_DPAD_RIGHT = 43,
    FREESTICK_INPUT_LEFT_X = 60,
    FREESTICK_INPUT_LEFT_Y = 61,
    FREESTICK_INPUT_RIGHT_X = 62,
    FREESTICK_INPUT_RIGHT_Y = 63,
    FREESTICK_INPUT_X3 = 64,
    FREESTICK_INPUT_Y3 = 65,
    FREESTICK_INPUT_LEFT_TRIGGER = 80,  /* analog */
    FREESTICK_INPUT_RIGHT_TRIGGER = 81, /* analog */
    /* An element with no mapping, by the kind FreeStick guessed from its range. */
    FREESTICK_INPUT_UNKNOWN_BUTTON = 100,
    FREESTICK_INPUT_UNKNOWN_AXIS = 101,
    FREESTICK_INPUT_UNKNOWN_DPAD = 102,
    FREESTICK_INPUT_UNKNOWN = 103,
    /* For range mappings only. */
    FREESTICK_INPUT_COMBINED_TRIGGERS = 120,          /* one axis for both triggers; left toward the minimum */
    FREESTICK_INPUT_COMBINED_TRIGGERS_REVERSED = 121, /* left toward the maximum */
    FREESTICK_INPUT_LAST_VALUE_UP = 122               /* releases the input the element last pressed (a hat at rest) */
};

enum freestick_event_type {
    FREESTICK_EVENT_CONNECTED = 1,
    FREESTICK_EVENT_DISCONNECTED = 2,
    FREESTICK_EVENT_BUTTON_DOWN = 3,
    FREESTICK_EVENT_BUTTON_UP = 4,
    FREESTICK_EVENT_MOVE = 5,          /* an axis, an analog trigger, or a button's changed pressure */
    FREESTICK_EVENT_UNKNOWN_INPUT = 6, /* an element without a mapping */
    FREESTICK_EVENT_RAW_INPUT = 7,     /* an element value before mapping (see freestick_set_raw_input) */
    FREESTICK_EVENT_OVERFLOW = 8       /* events were lost: re-read the controller list */
};

enum freestick_action {
    FREESTICK_ACTION_RELEASED = 0,
    FREESTICK_ACTION_PRESSED = 1,
    FREESTICK_ACTION_CHANGED = 2
};

/* The kind of a source time: when the platform received the input. */
enum freestick_time_kind {
    FREESTICK_TIME_UNAVAILABLE = 0,
    FREESTICK_TIME_OS_EVENT = 1,      /* when the operating system or browser received the input */
    FREESTICK_TIME_POLLED_SAMPLE = 2  /* when FreeStick polled the value */
};

/* The clock of a source time. Only times on the same clock compare. */
enum freestick_clock {
    FREESTICK_CLOCK_UNKNOWN = 0,
    FREESTICK_CLOCK_APPLE_MACH_ABSOLUTE = 1,   /* stops while the system sleeps */
    FREESTICK_CLOCK_APPLE_GAME_CONTROLLER = 2, /* GameController's lastEventTimestamp */
    FREESTICK_CLOCK_ANDROID_MONOTONIC = 3,     /* CLOCK_MONOTONIC */
    FREESTICK_CLOCK_BROWSER_PERFORMANCE = 4    /* the page's performance.now() */
};

/* freestick_device_info.vibration flags. */
enum freestick_vibration {
    FREESTICK_VIBRATION_STRENGTH = 1,        /* freestick_vibrate sets the strength */
    FREESTICK_VIBRATION_SEPARATE_MOTORS = 2, /* the weak and strong motors separately */
    FREESTICK_VIBRATION_DURATION = 4,        /* freestick_vibrate sets the duration */
    FREESTICK_VIBRATION_STOP = 8             /* freestick_stop_vibration ends it early */
};

enum freestick_name {
    FREESTICK_NAME_DEVICE = 0,  /* the name FreeStick shows for the controller */
    FREESTICK_NAME_VENDOR = 1,
    FREESTICK_NAME_PRODUCT = 2
};

typedef struct freestick_options {
    uint32_t struct_size;    /* sizeof(freestick_options) */
    uint32_t api_version;    /* FREESTICK_C_VERSION */
    uint32_t event_capacity; /* events queued between reads; 0 for the default (1024) */
    uint32_t raw_input;      /* 1: queue FREESTICK_EVENT_RAW_INPUT events from the start */
    uint32_t disabled_fallbacks; /* freestick_fallback flags of mappings not to use; 0 for none */
} freestick_options;

typedef struct freestick_event {
    uint64_t sequence;       /* 1 for the first event; lost events also count */
    int64_t observed_ns;     /* freestick_now_ns() when FreeStick queued the event */
    int64_t source_time_ns;  /* when the platform received the input, on source_clock */
    uint32_t type;           /* freestick_event_type */
    uint32_t device_id;
    uint32_t element_id;     /* the element that changed; 0 for connections and overflow */
    int32_t input;           /* freestick_input */
    uint32_t action;         /* freestick_action */
    float value;             /* sticks -1 (left, up)..1; triggers 0 (at rest)..1; buttons 0 released and
                                1 pressed, or in between where the platform reports how hard a button is
                                pressed (Apple Game Controller); an axis without a mapping -1..1 */
    float previous_value;    /* the input's value before this event; 0 when it had not reported */
    int32_t raw_value;       /* the element's value before mapping (raw input events) */
    int32_t raw_minimum;     /* the element's range (raw input events) */
    int32_t raw_maximum;
    uint32_t raw_value_source; /* freestick_info_source of raw_value */
    uint32_t source_time;    /* freestick_time_kind */
    uint32_t source_clock;   /* freestick_clock */
    uint32_t source_resolution_ns; /* 0 when not known */
    uint32_t lost_count;     /* overflow events: how many events were lost */
    uint32_t connection;     /* the controller's connection number (freestick_device_info); 0 for overflow */
} freestick_event;

typedef struct freestick_device_info {
    uint32_t struct_size;   /* sizeof(freestick_device_info) */
    uint32_t device_id;
    uint32_t api;           /* freestick_api */
    uint32_t vendor_id;
    uint32_t product_id;
    uint32_t vendor_id_source;  /* freestick_info_source */
    uint32_t product_id_source;
    uint32_t vendor_name_source;
    uint32_t product_name_source;
    uint32_t element_count;
    uint32_t button_count;
    uint32_t axis_count;
    uint32_t hat_count;
    uint32_t trigger_count;
    uint32_t unknown_count; /* elements whose kind is not reported */
    uint32_t elements_source;
    uint32_t input_count;   /* logical inputs: freestick_get_device_inputs */
    uint32_t mapping_source; /* freestick_mapping_source */
    uint32_t raw_value_source; /* where raw input values come from; UNKNOWN: none are reported */
    uint32_t force_feedback;   /* 1: the platform reports that it can rumble the controller */
    uint32_t vibration;        /* freestick_vibration flags */
    uint32_t connection;       /* new for each connection, never reused by this context; device_id can be
                                  reused after a controller disconnects */
} freestick_device_info;

#define FREESTICK_ELEMENT_MAX_INPUTS 8

typedef struct freestick_element_info {
    uint32_t element_id;
    uint32_t kind;          /* freestick_element_kind */
    uint32_t kind_source;
    int32_t minimum;
    int32_t maximum;
    uint32_t range_source;
    uint32_t usage_page;    /* HID usage page and usage, where usage_source is not UNKNOWN */
    uint32_t usage;
    uint32_t usage_source;
    uint32_t mapping_source;
    uint32_t has_reported_value; /* 1 once the element has reported a value */
    uint32_t input_count;   /* logical inputs mapped to it; the first FREESTICK_ELEMENT_MAX_INPUTS are in inputs */
    int32_t inputs[FREESTICK_ELEMENT_MAX_INPUTS];
} freestick_element_info;

/* The current state of one logical input, as its last event reported it. */
typedef struct freestick_input_state {
    uint64_t sequence;       /* the sequence of the event that last changed it; 0 when it has not
                                reported since this context saw the controller connect */
    int64_t observed_ns;     /* observed_ns of that event */
    int32_t input;           /* freestick_input */
    uint32_t action;         /* a button: pressed (while it is held) or released; else changed */
    float value;             /* value of that event */
    uint32_t element_id;     /* the element that changed it */
} freestick_input_state;

/* Library information; no context needed. */
FREESTICK_C_FUNCTION(uint32_t) freestick_api_version(void);   /* FREESTICK_C_VERSION of the library */
FREESTICK_C_FUNCTION(const char *) freestick_core_version(void); /* FreeStick's version, for example "1.1.0" */
FREESTICK_C_FUNCTION(const char *) freestick_status_name(freestick_status status);
/* A monotonic clock in nanoseconds, the one observed_ns uses. Its origin is
 * arbitrary: compare it only with itself (for example, now minus observed_ns
 * is how long an event waited in the queue). */
FREESTICK_C_FUNCTION(int64_t) freestick_now_ns(void);

/* Creates a context and starts the platform's controller backends. options
 * may be null for the defaults. On Apple platforms and Android it must be
 * called on the main thread (FREESTICK_ERROR_WRONG_THREAD otherwise), where
 * the platform delivers controller input. */
FREESTICK_C_FUNCTION(freestick_status) freestick_create(const freestick_options *options, freestick_context **out_context);
/* Stops the backends and frees the context, on the owner thread (from
 * another thread it does nothing). Null is ignored. */
FREESTICK_C_FUNCTION(void) freestick_destroy(freestick_context *context);
/* Destroys every context created on the calling thread that is not yet
 * destroyed, and returns how many. For environments that restart an
 * application's code inside a running process (a development hot restart, for
 * example), where the earlier code's contexts would otherwise stay open.
 * Contexts made on other threads are not touched. */
FREESTICK_C_FUNCTION(uint32_t) freestick_destroy_all(void);
/* Reads new input on backends that poll and queues events. */
FREESTICK_C_FUNCTION(freestick_status) freestick_update(freestick_context *context);
/* freestick_update until events are waiting to be read or timeout_ms have
 * passed. For programs without an event loop of their own, such as console
 * programs and scripts: on Apple platforms controller input arrives through
 * the main thread's run loop, which this runs meanwhile. Programs with a user
 * interface or a game loop call freestick_update instead.
 * *out_count is the number of events waiting.
 * FREESTICK_ERROR_UNSUPPORTED in browsers and on Android, where input cannot
 * arrive while the main thread waits. */
FREESTICK_C_FUNCTION(freestick_status) freestick_wait(freestick_context *context, uint32_t timeout_ms,
                                                      uint32_t *out_count);
/* The message of the last error on this context ("" when none); valid until
 * the next call with the context. */
FREESTICK_C_FUNCTION(const char *) freestick_last_error(freestick_context *context);

/* Copies up to capacity queued events, oldest first, and removes them from the
 * queue. event_size: sizeof(freestick_event). */
FREESTICK_C_FUNCTION(freestick_status) freestick_read_events(freestick_context *context, freestick_event *events,
                                                             uint32_t capacity, uint32_t event_size, uint32_t *out_count);
/* Queue raw input events (1) or stop (0). Off costs nothing. */
FREESTICK_C_FUNCTION(freestick_status) freestick_set_raw_input(freestick_context *context, uint32_t enabled);

/* The connected controllers' IDs, ascending. *out_count is always the number
 * connected; FREESTICK_ERROR_BUFFER_TOO_SMALL when it exceeds capacity. */
FREESTICK_C_FUNCTION(freestick_status) freestick_get_device_ids(freestick_context *context, uint32_t *ids,
                                                                uint32_t capacity, uint32_t *out_count);
/* info->struct_size must be set. */
FREESTICK_C_FUNCTION(freestick_status) freestick_get_device_info(freestick_context *context, uint32_t device_id,
                                                                 freestick_device_info *info);
/* A UTF-8 name (freestick_name). *out_length is the length without the NUL;
 * the name is copied with a NUL when length < capacity, otherwise
 * FREESTICK_ERROR_BUFFER_TOO_SMALL. An unknown name has length 0. */
FREESTICK_C_FUNCTION(freestick_status) freestick_get_device_name(freestick_context *context, uint32_t device_id,
                                                                 uint32_t which, char *buffer, uint32_t capacity,
                                                                 uint32_t *out_length);
/* The logical inputs (freestick_input) the controller has, ascending. */
FREESTICK_C_FUNCTION(freestick_status) freestick_get_device_inputs(freestick_context *context, uint32_t device_id,
                                                                   int32_t *inputs, uint32_t capacity,
                                                                   uint32_t *out_count);
/* The controller's elements. element_size: sizeof(freestick_element_info). */
FREESTICK_C_FUNCTION(freestick_status) freestick_get_elements(freestick_context *context, uint32_t device_id,
                                                              freestick_element_info *elements, uint32_t capacity,
                                                              uint32_t element_size, uint32_t *out_count);
/* The English name of a physical control from its HID usage page and usage
 * (freestick_element_info), for elements without a mapping: "Button 3", "X
 * axis", "Hat switch". Copied as freestick_get_device_name copies a name;
 * length 0 for a usage without a common name. No context needed. */
FREESTICK_C_FUNCTION(freestick_status) freestick_element_label(uint32_t usage_page, uint32_t usage, char *buffer,
                                                               uint32_t capacity, uint32_t *out_length);

/* The current state of each logical input of a controller, ascending by
 * input: the inputs freestick_get_device_inputs lists and any other mapped
 * input that has reported. Elements without a mapping (unknown inputs) are
 * not included. The state includes events still queued and events lost to an
 * overflow: after FREESTICK_EVENT_OVERFLOW, read the states again, and skip a
 * queued event for an input whose state sequence is the same or later.
 * state_size: sizeof(freestick_input_state). */
FREESTICK_C_FUNCTION(freestick_status) freestick_get_input_states(freestick_context *context, uint32_t device_id,
                                                                  freestick_input_state *states, uint32_t capacity,
                                                                  uint32_t state_size, uint32_t *out_count);

/* Mappings, by vendor and product ID, on backends that use FreeStick's
 * mapping tables (IOHID, WebHID, DirectInput). Connected controllers pick up
 * a change straight away. */
FREESTICK_C_FUNCTION(freestick_status) freestick_add_button_mapping(freestick_context *context, uint32_t vendor_id,
                                                                    uint32_t product_id, uint32_t element_id,
                                                                    int32_t input);
/* The element's values minimum..maximum map to input with action
 * (FREESTICK_ACTION_CHANGED for axes and triggers, PRESSED for a hat
 * position). */
FREESTICK_C_FUNCTION(freestick_status) freestick_add_range_mapping(freestick_context *context, uint32_t vendor_id,
                                                                   uint32_t product_id, uint32_t element_id,
                                                                   int32_t minimum, int32_t maximum, int32_t input,
                                                                   uint32_t action);
/* Removes every mapping of a vendor and product ID, built-in ones included. */
FREESTICK_C_FUNCTION(freestick_status) freestick_remove_mappings(freestick_context *context, uint32_t vendor_id,
                                                                 uint32_t product_id);
FREESTICK_C_FUNCTION(freestick_status) freestick_get_mapping_source(freestick_context *context, uint32_t vendor_id,
                                                                    uint32_t product_id, uint32_t *out_source);
/* Uses another copy of the community list, such as a newer one the
 * application downloaded, in place of the one bundled with FreeStick: the
 * UTF-8 text of SDL_GameControllerDB's gamecontrollerdb.txt, length bytes.
 * The text is not kept. Connected controllers follow straight away.
 * *out_count is the number of controllers in the list;
 * FREESTICK_ERROR_INVALID_ARGUMENT, with the current list kept, when the
 * text has no usable entry. */
FREESTICK_C_FUNCTION(freestick_status) freestick_load_community_mappings(freestick_context *context, const char *text,
                                                                         uint32_t length, uint32_t *out_count);

/* Rumble. freestick_rumble plays the controller's default pattern;
 * freestick_vibrate sets the weak (high-frequency) and strong (low-frequency)
 * motors, 0 to 1, for duration_ms (see freestick_device_info.vibration). */
FREESTICK_C_FUNCTION(freestick_status) freestick_rumble(freestick_context *context, uint32_t device_id);
FREESTICK_C_FUNCTION(freestick_status) freestick_vibrate(freestick_context *context, uint32_t device_id, float weak,
                                                         float strong, uint32_t duration_ms);
FREESTICK_C_FUNCTION(freestick_status) freestick_stop_vibration(freestick_context *context, uint32_t device_id);

#ifdef __cplusplus
}
#endif

#endif /* FREESTICK_C_H */
