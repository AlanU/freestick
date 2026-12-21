// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).

#include "freestick_node.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <cstdint>
#include <vector>

#ifdef WEB_ENABLED
#include <emscripten.h>
#endif

using namespace godot;

#ifdef FREESTICK_GODOT_TESTS
extern "C" freestick_status freestick_test_create(const freestick_options *options, freestick_context **out_context);
#define FREESTICK_GODOT_CREATE freestick_test_create
#elif defined(ANDROID_ENABLED)
#include <freestick_c_internal.h>
// Godot runs scripts on its render thread; the addon's Android plugin brings
// all of FreeStick's input there.
#define FREESTICK_GODOT_CREATE(m_options, r_context) freestick_c::createWithManager(m_options, nullptr, r_context, true)
#else
#define FREESTICK_GODOT_CREATE freestick_create
#endif

namespace {

Error to_error(freestick_status p_status) {
	switch (p_status) {
		case FREESTICK_OK:
			return OK;
		case FREESTICK_ERROR_INVALID_ARGUMENT:
			return ERR_INVALID_PARAMETER;
		case FREESTICK_ERROR_NOT_FOUND:
			return ERR_DOES_NOT_EXIST;
		case FREESTICK_ERROR_UNSUPPORTED:
			return ERR_UNAVAILABLE;
		default:
			return FAILED;
	}
}

// GDScript's integers have 64 bits. IDs that do not fit must not become
// another controller's.
bool fits(int64_t p_value) {
	return p_value >= 0 && p_value <= UINT32_MAX;
}

bool fits_signed(int64_t p_value) {
	return p_value >= INT32_MIN && p_value <= INT32_MAX;
}

// Reads an array of the C API, growing the buffer while it is too small.
// False when the controller is not connected.
template <typename T, typename Read>
bool read_all(std::vector<T> &r_items, uint32_t p_capacity, Read p_read) {
	uint32_t count = p_capacity;
	freestick_status status = FREESTICK_ERROR_BUFFER_TOO_SMALL;
	while (status == FREESTICK_ERROR_BUFFER_TOO_SMALL) {
		r_items.resize(count);
		status = p_read(r_items.data(), static_cast<uint32_t>(r_items.size()), &count);
	}
	r_items.resize(status == FREESTICK_OK ? count : 0);
	return status == FREESTICK_OK;
}

PackedInt32Array to_array(const int32_t *p_inputs, uint32_t p_count) {
	PackedInt32Array array;
	array.resize(p_count);
	for (uint32_t i = 0; i < p_count; i++) {
		array.set(i, p_inputs[i]);
	}
	return array;
}

#ifdef WEB_ENABLED
// The browser answers a request for a controller some frames later, possibly
// after the node that asked is gone.
enum { NO_REQUEST = -2, REQUEST_OPEN = -1 }; // or the number of controllers chosen
int browser_request = NO_REQUEST;
#endif

#ifdef ANDROID_ENABLED
// The addon's Android plugin passes Android's input on while a node runs.
int running_nodes = 0;

Object *android_plugin() {
	Engine *engine = Engine::get_singleton();
	return engine->has_singleton("FreeStickAndroid") ? engine->get_singleton("FreeStickAndroid") : nullptr;
}
#endif

} // namespace

FreeStick::FreeStick() {
	// Controllers are followed while the game is paused, and before the other
	// nodes process the frame.
	set_process_mode(PROCESS_MODE_ALWAYS);
	set_process_priority(-100);
}

FreeStick::~FreeStick() {
	stop();
}

void FreeStick::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE:
			if (!Engine::get_singleton()->is_editor_hint()) {
				start();
			}
			break;
		case NOTIFICATION_EXIT_TREE:
			stop();
			break;
		case NOTIFICATION_INTERNAL_PROCESS:
			process_events();
			break;
	}
}

void FreeStick::start() {
	if (context != nullptr) {
		return;
	}
	freestick_options options = {};
	options.struct_size = sizeof(options);
	options.api_version = FREESTICK_C_VERSION;
	options.raw_input = raw_input;
	options.disabled_fallbacks = (community_mappings ? 0 : FREESTICK_FALLBACK_COMMUNITY) |
			(automatic_mappings ? 0 : FREESTICK_FALLBACK_AUTOMATIC);
	const freestick_status status = FREESTICK_GODOT_CREATE(&options, &context);
	ERR_FAIL_COND_MSG(status != FREESTICK_OK, vformat("FreeStick could not start: %s.", freestick_status_name(status)));
#ifdef WEB_ENABLED
	// Controllers the player allowed on an earlier visit.
	EM_ASM({ if (Module['freestickWebHID']) Module['freestickWebHID']['start'](); });
#endif
#ifdef ANDROID_ENABLED
	running_nodes++;
	if (Object *plugin = android_plugin()) {
		plugin->call("attach");
	} else {
		ERR_PRINT("FreeStick finds no controllers: export with Gradle and the FreeStick plugin enabled (see the addon's README).");
	}
#endif
	set_process_internal(true);
}

void FreeStick::stop() {
	if (context == nullptr) {
		return;
	}
#ifdef ANDROID_ENABLED
	if (--running_nodes == 0) {
		if (Object *plugin = android_plugin()) {
			plugin->call("detach");
		}
	}
#endif
	freestick_destroy(context);
	context = nullptr;
	set_process_internal(false);
}

void FreeStick::process_events() {
	if (context == nullptr) {
		return;
	}
#ifdef WEB_ENABLED
	if (browser_request >= 0) {
		const int count = browser_request;
		browser_request = NO_REQUEST;
		emit_signal("controller_request_finished", count);
		if (context == nullptr) {
			return;
		}
	}
#endif
	freestick_update(context);
	freestick_event events[64];
	uint32_t count = 64;
	while (count == 64) {
		count = 0;
		freestick_read_events(context, events, 64, sizeof(freestick_event), &count);
		for (uint32_t i = 0; i < count; i++) {
			report(events[i]);
			// A signal's receiver can take this node out of the tree.
			if (context == nullptr) {
				return;
			}
		}
	}
}

void FreeStick::report(const freestick_event &p_event) {
	const int64_t device_id = p_event.device_id;
	const ControllerInput input = static_cast<ControllerInput>(p_event.input);
	switch (p_event.type) {
		case FREESTICK_EVENT_CONNECTED:
			emit_signal("controller_connected", device_id);
			break;
		case FREESTICK_EVENT_DISCONNECTED:
			emit_signal("controller_disconnected", device_id);
			break;
		case FREESTICK_EVENT_BUTTON_DOWN:
			emit_signal("input_pressed", device_id, input);
			break;
		case FREESTICK_EVENT_BUTTON_UP:
			emit_signal("input_released", device_id, input);
			break;
		case FREESTICK_EVENT_MOVE:
			emit_signal("input_moved", device_id, input, p_event.value);
			break;
		case FREESTICK_EVENT_UNKNOWN_INPUT:
			emit_signal("unmapped_input", device_id, static_cast<int64_t>(p_event.element_id), p_event.value);
			break;
		case FREESTICK_EVENT_RAW_INPUT:
			emit_signal("raw_input_changed", device_id, static_cast<int64_t>(p_event.element_id), p_event.raw_value,
					p_event.raw_minimum, p_event.raw_maximum);
			break;
		case FREESTICK_EVENT_OVERFLOW:
			emit_signal("events_lost", static_cast<int64_t>(p_event.lost_count));
			break;
		default:
			break; // from a newer FreeStick
	}
}

String FreeStick::get_core_version() {
	return freestick_core_version();
}

void FreeStick::set_raw_input(bool p_enabled) {
	raw_input = p_enabled;
	if (context != nullptr) {
		freestick_set_raw_input(context, p_enabled);
	}
}

void FreeStick::set_community_mappings(bool p_enabled) {
	ERR_FAIL_COND_MSG(context != nullptr, "Set community_mappings before the FreeStick node enters the tree.");
	community_mappings = p_enabled;
}

void FreeStick::set_automatic_mappings(bool p_enabled) {
	ERR_FAIL_COND_MSG(context != nullptr, "Set automatic_mappings before the FreeStick node enters the tree.");
	automatic_mappings = p_enabled;
}

bool FreeStick::can_request_controller() const {
#ifdef WEB_ENABLED
	return context != nullptr && EM_ASM_INT({
		return Module['freestickWebHID'] && Module['freestickWebHID']['supported'] ? 1 : 0;
	}) != 0;
#else
	return false;
#endif
}

Error FreeStick::request_controller() {
	ERR_FAIL_NULL_V_MSG(context, ERR_UNCONFIGURED, "The FreeStick node is not in the tree.");
	if (!can_request_controller()) {
		return ERR_UNAVAILABLE;
	}
#ifdef WEB_ENABLED
	if (browser_request != NO_REQUEST) {
		return ERR_BUSY;
	}
	browser_request = REQUEST_OPEN;
	EM_ASM({
		Module['freestickWebHID']['requestDevice']().catch(function (error) {
			console.warn('FreeStick: the browser did not ask for a controller: ' + error);
			return 0;
		}).then(function (count) { HEAP32[$0 >> 2] = count; });
	}, &browser_request);
#endif
	return OK;
}

PackedInt32Array FreeStick::get_device_ids() {
	std::vector<uint32_t> ids;
	if (context != nullptr) {
		read_all(ids, 8, [this](uint32_t *r_ids, uint32_t p_capacity, uint32_t *r_count) {
			return freestick_get_device_ids(context, r_ids, p_capacity, r_count);
		});
	}
	PackedInt32Array array;
	for (const uint32_t id : ids) {
		array.push_back(static_cast<int32_t>(id));
	}
	return array;
}

String FreeStick::get_name_of(uint32_t p_device_id, uint32_t p_which) {
	std::vector<char> name(256);
	uint32_t length = 0;
	freestick_status status = freestick_get_device_name(context, p_device_id, p_which, name.data(),
			static_cast<uint32_t>(name.size()), &length);
	if (status == FREESTICK_ERROR_BUFFER_TOO_SMALL) {
		name.resize(length + 1);
		status = freestick_get_device_name(context, p_device_id, p_which, name.data(),
				static_cast<uint32_t>(name.size()), &length);
	}
	return status == FREESTICK_OK ? String::utf8(name.data(), length) : String();
}

Dictionary FreeStick::get_controller(int64_t p_device_id) {
	Dictionary controller;
	freestick_device_info info = {};
	info.struct_size = sizeof(info);
	if (context == nullptr || !fits(p_device_id) ||
			freestick_get_device_info(context, static_cast<uint32_t>(p_device_id), &info) != FREESTICK_OK) {
		return controller;
	}
	std::vector<int32_t> inputs;
	read_all(inputs, 64, [&](int32_t *r_inputs, uint32_t p_capacity, uint32_t *r_count) {
		return freestick_get_device_inputs(context, info.device_id, r_inputs, p_capacity, r_count);
	});
	controller["id"] = info.device_id;
	controller["connection"] = info.connection;
	controller["name"] = get_name_of(info.device_id, FREESTICK_NAME_DEVICE);
	controller["vendor_name"] = get_name_of(info.device_id, FREESTICK_NAME_VENDOR);
	controller["product_name"] = get_name_of(info.device_id, FREESTICK_NAME_PRODUCT);
	controller["api"] = info.api;
	controller["vendor_id"] = info.vendor_id;
	controller["product_id"] = info.product_id;
	controller["vendor_id_source"] = info.vendor_id_source;
	controller["product_id_source"] = info.product_id_source;
	controller["element_count"] = info.element_count;
	controller["button_count"] = info.button_count;
	controller["axis_count"] = info.axis_count;
	controller["hat_count"] = info.hat_count;
	controller["trigger_count"] = info.trigger_count;
	controller["inputs"] = to_array(inputs.data(), static_cast<uint32_t>(inputs.size()));
	controller["mapping_source"] = info.mapping_source;
	controller["raw_value_source"] = info.raw_value_source;
	controller["force_feedback"] = info.force_feedback != 0;
	controller["vibration"] = info.vibration;
	return controller;
}

TypedArray<Dictionary> FreeStick::get_elements(int64_t p_device_id) {
	TypedArray<Dictionary> array;
	if (context == nullptr || !fits(p_device_id)) {
		return array;
	}
	std::vector<freestick_element_info> elements;
	read_all(elements, 32, [&](freestick_element_info *r_elements, uint32_t p_capacity, uint32_t *r_count) {
		return freestick_get_elements(context, static_cast<uint32_t>(p_device_id), r_elements, p_capacity,
				sizeof(freestick_element_info), r_count);
	});
	for (const freestick_element_info &info : elements) {
		char label[128] = "";
		uint32_t length = 0;
		if (info.usage_source != FREESTICK_SOURCE_UNKNOWN) {
			freestick_element_label(info.usage_page, info.usage, label, sizeof(label), &length);
		}
		Dictionary element;
		element["id"] = info.element_id;
		element["label"] = String::utf8(label);
		element["kind"] = info.kind;
		element["minimum"] = info.minimum;
		element["maximum"] = info.maximum;
		element["usage_page"] = info.usage_page;
		element["usage"] = info.usage;
		element["usage_source"] = info.usage_source;
		element["inputs"] = to_array(info.inputs, MIN(info.input_count, static_cast<uint32_t>(FREESTICK_ELEMENT_MAX_INPUTS)));
		element["mapping_source"] = info.mapping_source;
		element["has_reported_value"] = info.has_reported_value != 0;
		array.push_back(element);
	}
	return array;
}

bool FreeStick::find_state(int64_t p_device_id, ControllerInput p_input, freestick_input_state &r_state) {
	if (context == nullptr || !fits(p_device_id)) {
		return false;
	}
	// More than the named inputs there are, so that polling allocates nothing.
	freestick_input_state states[128];
	uint32_t count = 0;
	if (freestick_get_input_states(context, static_cast<uint32_t>(p_device_id), states, 128, sizeof(states[0]), &count) !=
			FREESTICK_OK) {
		return false;
	}
	for (uint32_t i = 0; i < count; i++) {
		if (states[i].input == p_input) {
			r_state = states[i];
			return states[i].sequence != 0;
		}
	}
	return false;
}

bool FreeStick::is_pressed(int64_t p_device_id, ControllerInput p_input) {
	freestick_input_state state;
	return find_state(p_device_id, p_input, state) && state.action == FREESTICK_ACTION_PRESSED;
}

double FreeStick::get_value(int64_t p_device_id, ControllerInput p_input) {
	freestick_input_state state;
	return find_state(p_device_id, p_input, state) ? state.value : 0.0;
}

Error FreeStick::add_button_mapping(int64_t p_vendor_id, int64_t p_product_id, int64_t p_element_id, ControllerInput p_input) {
	ERR_FAIL_NULL_V_MSG(context, ERR_UNCONFIGURED, "The FreeStick node is not in the tree.");
	ERR_FAIL_COND_V(!fits(p_vendor_id) || !fits(p_product_id) || !fits(p_element_id), ERR_INVALID_PARAMETER);
	return to_error(freestick_add_button_mapping(context, static_cast<uint32_t>(p_vendor_id),
			static_cast<uint32_t>(p_product_id), static_cast<uint32_t>(p_element_id), p_input));
}

Error FreeStick::add_range_mapping(int64_t p_vendor_id, int64_t p_product_id, int64_t p_element_id, int64_t p_minimum,
		int64_t p_maximum, ControllerInput p_input, InputAction p_action) {
	ERR_FAIL_NULL_V_MSG(context, ERR_UNCONFIGURED, "The FreeStick node is not in the tree.");
	ERR_FAIL_COND_V(!fits(p_vendor_id) || !fits(p_product_id) || !fits(p_element_id), ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(!fits_signed(p_minimum) || !fits_signed(p_maximum), ERR_INVALID_PARAMETER);
	return to_error(freestick_add_range_mapping(context, static_cast<uint32_t>(p_vendor_id),
			static_cast<uint32_t>(p_product_id), static_cast<uint32_t>(p_element_id), static_cast<int32_t>(p_minimum),
			static_cast<int32_t>(p_maximum), p_input, p_action));
}

Error FreeStick::remove_mappings(int64_t p_vendor_id, int64_t p_product_id) {
	ERR_FAIL_NULL_V_MSG(context, ERR_UNCONFIGURED, "The FreeStick node is not in the tree.");
	ERR_FAIL_COND_V(!fits(p_vendor_id) || !fits(p_product_id), ERR_INVALID_PARAMETER);
	return to_error(freestick_remove_mappings(context, static_cast<uint32_t>(p_vendor_id), static_cast<uint32_t>(p_product_id)));
}

FreeStick::MappingSource FreeStick::get_mapping_source(int64_t p_vendor_id, int64_t p_product_id) {
	ERR_FAIL_NULL_V_MSG(context, MAPPING_NONE, "The FreeStick node is not in the tree.");
	ERR_FAIL_COND_V(!fits(p_vendor_id) || !fits(p_product_id), MAPPING_NONE);
	uint32_t source = FREESTICK_MAPPING_NONE;
	freestick_get_mapping_source(context, static_cast<uint32_t>(p_vendor_id), static_cast<uint32_t>(p_product_id), &source);
	return static_cast<MappingSource>(source);
}

int64_t FreeStick::load_community_mappings(const String &p_text) {
	ERR_FAIL_NULL_V_MSG(context, 0, "The FreeStick node is not in the tree.");
	const CharString text = p_text.utf8();
	uint32_t count = 0;
	const freestick_status status =
			freestick_load_community_mappings(context, text.get_data(), static_cast<uint32_t>(text.length()), &count);
	ERR_FAIL_COND_V_MSG(status != FREESTICK_OK, 0, vformat("FreeStick could not load the mappings: %s.", freestick_status_name(status)));
	return count;
}

Error FreeStick::rumble(int64_t p_device_id) {
	ERR_FAIL_NULL_V_MSG(context, ERR_UNCONFIGURED, "The FreeStick node is not in the tree.");
	ERR_FAIL_COND_V(!fits(p_device_id), ERR_INVALID_PARAMETER);
	return to_error(freestick_rumble(context, static_cast<uint32_t>(p_device_id)));
}

Error FreeStick::vibrate(int64_t p_device_id, double p_weak, double p_strong, double p_duration) {
	ERR_FAIL_NULL_V_MSG(context, ERR_UNCONFIGURED, "The FreeStick node is not in the tree.");
	// Not "outside the range", so that a NaN fails too.
	ERR_FAIL_COND_V(!fits(p_device_id) || !(p_duration >= 0.0 && p_duration <= UINT32_MAX / 1000.0), ERR_INVALID_PARAMETER);
	return to_error(freestick_vibrate(context, static_cast<uint32_t>(p_device_id), static_cast<float>(p_weak),
			static_cast<float>(p_strong), static_cast<uint32_t>(p_duration * 1000.0 + 0.5)));
}

Error FreeStick::stop_vibration(int64_t p_device_id) {
	ERR_FAIL_NULL_V_MSG(context, ERR_UNCONFIGURED, "The FreeStick node is not in the tree.");
	ERR_FAIL_COND_V(!fits(p_device_id), ERR_INVALID_PARAMETER);
	return to_error(freestick_stop_vibration(context, static_cast<uint32_t>(p_device_id)));
}

void FreeStick::_bind_methods() {
	ClassDB::bind_static_method("FreeStick", D_METHOD("get_core_version"), &FreeStick::get_core_version);
	ClassDB::bind_method(D_METHOD("set_raw_input", "enabled"), &FreeStick::set_raw_input);
	ClassDB::bind_method(D_METHOD("is_raw_input"), &FreeStick::is_raw_input);
	ClassDB::bind_method(D_METHOD("set_community_mappings", "enabled"), &FreeStick::set_community_mappings);
	ClassDB::bind_method(D_METHOD("is_community_mappings"), &FreeStick::is_community_mappings);
	ClassDB::bind_method(D_METHOD("set_automatic_mappings", "enabled"), &FreeStick::set_automatic_mappings);
	ClassDB::bind_method(D_METHOD("is_automatic_mappings"), &FreeStick::is_automatic_mappings);
	ClassDB::bind_method(D_METHOD("is_running"), &FreeStick::is_running);
	ClassDB::bind_method(D_METHOD("can_request_controller"), &FreeStick::can_request_controller);
	ClassDB::bind_method(D_METHOD("request_controller"), &FreeStick::request_controller);
	ClassDB::bind_method(D_METHOD("get_device_ids"), &FreeStick::get_device_ids);
	ClassDB::bind_method(D_METHOD("get_controller", "device_id"), &FreeStick::get_controller);
	ClassDB::bind_method(D_METHOD("get_elements", "device_id"), &FreeStick::get_elements);
	ClassDB::bind_method(D_METHOD("is_pressed", "device_id", "input"), &FreeStick::is_pressed);
	ClassDB::bind_method(D_METHOD("get_value", "device_id", "input"), &FreeStick::get_value);
	ClassDB::bind_method(D_METHOD("add_button_mapping", "vendor_id", "product_id", "element_id", "input"),
			&FreeStick::add_button_mapping);
	ClassDB::bind_method(D_METHOD("add_range_mapping", "vendor_id", "product_id", "element_id", "minimum", "maximum", "input",
								 "action"),
			&FreeStick::add_range_mapping, DEFVAL(ACTION_CHANGED));
	ClassDB::bind_method(D_METHOD("remove_mappings", "vendor_id", "product_id"), &FreeStick::remove_mappings);
	ClassDB::bind_method(D_METHOD("get_mapping_source", "vendor_id", "product_id"), &FreeStick::get_mapping_source);
	ClassDB::bind_method(D_METHOD("load_community_mappings", "text"), &FreeStick::load_community_mappings);
	ClassDB::bind_method(D_METHOD("rumble", "device_id"), &FreeStick::rumble);
	ClassDB::bind_method(D_METHOD("vibrate", "device_id", "weak", "strong", "duration"), &FreeStick::vibrate);
	ClassDB::bind_method(D_METHOD("stop_vibration", "device_id"), &FreeStick::stop_vibration);

	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "raw_input"), "set_raw_input", "is_raw_input");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "community_mappings"), "set_community_mappings", "is_community_mappings");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "automatic_mappings"), "set_automatic_mappings", "is_automatic_mappings");

	const PropertyInfo device(Variant::INT, "device_id");
	const PropertyInfo input(Variant::INT, "input", PROPERTY_HINT_NONE, "",
			PROPERTY_USAGE_DEFAULT | PROPERTY_USAGE_CLASS_IS_ENUM, "FreeStick.ControllerInput");
	ADD_SIGNAL(MethodInfo("controller_connected", device));
	ADD_SIGNAL(MethodInfo("controller_disconnected", device));
	ADD_SIGNAL(MethodInfo("input_pressed", device, input));
	ADD_SIGNAL(MethodInfo("input_released", device, input));
	ADD_SIGNAL(MethodInfo("input_moved", device, input, PropertyInfo(Variant::FLOAT, "value")));
	ADD_SIGNAL(MethodInfo("unmapped_input", device, PropertyInfo(Variant::INT, "element_id"), PropertyInfo(Variant::FLOAT, "value")));
	ADD_SIGNAL(MethodInfo("raw_input_changed", device, PropertyInfo(Variant::INT, "element_id"), PropertyInfo(Variant::INT, "value"),
			PropertyInfo(Variant::INT, "minimum"), PropertyInfo(Variant::INT, "maximum")));
	ADD_SIGNAL(MethodInfo("events_lost", PropertyInfo(Variant::INT, "count")));
	ADD_SIGNAL(MethodInfo("controller_request_finished", PropertyInfo(Variant::INT, "count")));

	BIND_ENUM_CONSTANT(INPUT_NONE);
	BIND_ENUM_CONSTANT(INPUT_A);
	BIND_ENUM_CONSTANT(INPUT_B);
	BIND_ENUM_CONSTANT(INPUT_X);
	BIND_ENUM_CONSTANT(INPUT_Y);
	BIND_ENUM_CONSTANT(INPUT_LEFT_SHOULDER);
	BIND_ENUM_CONSTANT(INPUT_RIGHT_SHOULDER);
	BIND_ENUM_CONSTANT(INPUT_LEFT_SHOULDER2);
	BIND_ENUM_CONSTANT(INPUT_RIGHT_SHOULDER2);
	BIND_ENUM_CONSTANT(INPUT_SELECT);
	BIND_ENUM_CONSTANT(INPUT_START);
	BIND_ENUM_CONSTANT(INPUT_LEFT_STICK_BUTTON);
	BIND_ENUM_CONSTANT(INPUT_RIGHT_STICK_BUTTON);
	BIND_ENUM_CONSTANT(INPUT_BUTTON12);
	BIND_ENUM_CONSTANT(INPUT_BUTTON13);
	BIND_ENUM_CONSTANT(INPUT_BUTTON14);
	BIND_ENUM_CONSTANT(INPUT_BUTTON15);
	BIND_ENUM_CONSTANT(INPUT_BUTTON16);
	BIND_ENUM_CONSTANT(INPUT_CENTER);
	BIND_ENUM_CONSTANT(INPUT_BUTTON18);
	BIND_ENUM_CONSTANT(INPUT_BUTTON19);
	BIND_ENUM_CONSTANT(INPUT_BUTTON20);
	BIND_ENUM_CONSTANT(INPUT_BUTTON21);
	BIND_ENUM_CONSTANT(INPUT_BUTTON22);
	BIND_ENUM_CONSTANT(INPUT_BUTTON23);
	BIND_ENUM_CONSTANT(INPUT_BUTTON24);
	BIND_ENUM_CONSTANT(INPUT_HOME);
	BIND_ENUM_CONSTANT(INPUT_MISC1);
	BIND_ENUM_CONSTANT(INPUT_DPAD_UP);
	BIND_ENUM_CONSTANT(INPUT_DPAD_DOWN);
	BIND_ENUM_CONSTANT(INPUT_DPAD_LEFT);
	BIND_ENUM_CONSTANT(INPUT_DPAD_RIGHT);
	BIND_ENUM_CONSTANT(INPUT_LEFT_X);
	BIND_ENUM_CONSTANT(INPUT_LEFT_Y);
	BIND_ENUM_CONSTANT(INPUT_RIGHT_X);
	BIND_ENUM_CONSTANT(INPUT_RIGHT_Y);
	BIND_ENUM_CONSTANT(INPUT_X3);
	BIND_ENUM_CONSTANT(INPUT_Y3);
	BIND_ENUM_CONSTANT(INPUT_LEFT_TRIGGER);
	BIND_ENUM_CONSTANT(INPUT_RIGHT_TRIGGER);
	BIND_ENUM_CONSTANT(INPUT_UNKNOWN_BUTTON);
	BIND_ENUM_CONSTANT(INPUT_UNKNOWN_AXIS);
	BIND_ENUM_CONSTANT(INPUT_UNKNOWN_DPAD);
	BIND_ENUM_CONSTANT(INPUT_UNKNOWN);
	BIND_ENUM_CONSTANT(INPUT_COMBINED_TRIGGERS);
	BIND_ENUM_CONSTANT(INPUT_COMBINED_TRIGGERS_REVERSED);
	BIND_ENUM_CONSTANT(INPUT_LAST_VALUE_UP);
	BIND_ENUM_CONSTANT(ACTION_RELEASED);
	BIND_ENUM_CONSTANT(ACTION_PRESSED);
	BIND_ENUM_CONSTANT(ACTION_CHANGED);
	BIND_ENUM_CONSTANT(MAPPING_NONE);
	BIND_ENUM_CONSTANT(MAPPING_APPLICATION);
	BIND_ENUM_CONSTANT(MAPPING_BUILT_IN);
	BIND_ENUM_CONSTANT(MAPPING_PLATFORM);
	BIND_ENUM_CONSTANT(MAPPING_PROVIDER);
	BIND_ENUM_CONSTANT(MAPPING_COMMUNITY);
	BIND_ENUM_CONSTANT(MAPPING_AUTOMATIC);
	BIND_ENUM_CONSTANT(SOURCE_UNKNOWN);
	BIND_ENUM_CONSTANT(SOURCE_DEVICE);
	BIND_ENUM_CONSTANT(SOURCE_PLATFORM);
	BIND_ENUM_CONSTANT(SOURCE_MAPPING);
	BIND_ENUM_CONSTANT(SOURCE_OBSERVED);
	BIND_ENUM_CONSTANT(SOURCE_SUBSTITUTE);
	BIND_ENUM_CONSTANT(ELEMENT_UNKNOWN);
	BIND_ENUM_CONSTANT(ELEMENT_BUTTON);
	BIND_ENUM_CONSTANT(ELEMENT_AXIS);
	BIND_ENUM_CONSTANT(ELEMENT_HAT);
	BIND_ENUM_CONSTANT(ELEMENT_TRIGGER);
	BIND_ENUM_CONSTANT(API_UNKNOWN);
	BIND_ENUM_CONSTANT(API_IOHID);
	BIND_ENUM_CONSTANT(API_GAME_CONTROLLER);
	BIND_ENUM_CONSTANT(API_XINPUT);
	BIND_ENUM_CONSTANT(API_DIRECTINPUT);
	BIND_ENUM_CONSTANT(API_ANDROID);
	BIND_ENUM_CONSTANT(API_WEBHID);
	BIND_ENUM_CONSTANT(API_WEB_GAMEPAD);
	BIND_ENUM_CONSTANT(API_HIDRAW);
	BIND_ENUM_CONSTANT(API_EVDEV);
	BIND_BITFIELD_FLAG(VIBRATION_STRENGTH);
	BIND_BITFIELD_FLAG(VIBRATION_SEPARATE_MOTORS);
	BIND_BITFIELD_FLAG(VIBRATION_DURATION);
	BIND_BITFIELD_FLAG(VIBRATION_STOP);
}
