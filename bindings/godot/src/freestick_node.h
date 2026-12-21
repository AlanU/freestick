// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).

#pragma once

#include <freestick_c.h>

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/typed_array.hpp>

// Game controllers through FreeStick: see doc_classes/FreeStick.xml.
class FreeStick : public godot::Node {
	GDCLASS(FreeStick, godot::Node)

public:
	// The C API's values (freestick_input and so on).
	enum ControllerInput {
		INPUT_NONE = FREESTICK_INPUT_NONE,
		INPUT_A = FREESTICK_INPUT_A,
		INPUT_B = FREESTICK_INPUT_B,
		INPUT_X = FREESTICK_INPUT_X,
		INPUT_Y = FREESTICK_INPUT_Y,
		INPUT_LEFT_SHOULDER = FREESTICK_INPUT_LEFT_SHOULDER,
		INPUT_RIGHT_SHOULDER = FREESTICK_INPUT_RIGHT_SHOULDER,
		INPUT_LEFT_SHOULDER2 = FREESTICK_INPUT_LEFT_SHOULDER2,
		INPUT_RIGHT_SHOULDER2 = FREESTICK_INPUT_RIGHT_SHOULDER2,
		INPUT_SELECT = FREESTICK_INPUT_SELECT,
		INPUT_START = FREESTICK_INPUT_START,
		INPUT_LEFT_STICK_BUTTON = FREESTICK_INPUT_LEFT_STICK_BUTTON,
		INPUT_RIGHT_STICK_BUTTON = FREESTICK_INPUT_RIGHT_STICK_BUTTON,
		INPUT_BUTTON12 = FREESTICK_INPUT_BUTTON12,
		INPUT_BUTTON13 = FREESTICK_INPUT_BUTTON13,
		INPUT_BUTTON14 = FREESTICK_INPUT_BUTTON14,
		INPUT_BUTTON15 = FREESTICK_INPUT_BUTTON15,
		INPUT_BUTTON16 = FREESTICK_INPUT_BUTTON16,
		INPUT_CENTER = FREESTICK_INPUT_CENTER,
		INPUT_BUTTON18 = FREESTICK_INPUT_BUTTON18,
		INPUT_BUTTON19 = FREESTICK_INPUT_BUTTON19,
		INPUT_BUTTON20 = FREESTICK_INPUT_BUTTON20,
		INPUT_BUTTON21 = FREESTICK_INPUT_BUTTON21,
		INPUT_BUTTON22 = FREESTICK_INPUT_BUTTON22,
		INPUT_BUTTON23 = FREESTICK_INPUT_BUTTON23,
		INPUT_BUTTON24 = FREESTICK_INPUT_BUTTON24,
		INPUT_HOME = FREESTICK_INPUT_HOME,
		INPUT_MISC1 = FREESTICK_INPUT_MISC1,
		INPUT_DPAD_UP = FREESTICK_INPUT_DPAD_UP,
		INPUT_DPAD_DOWN = FREESTICK_INPUT_DPAD_DOWN,
		INPUT_DPAD_LEFT = FREESTICK_INPUT_DPAD_LEFT,
		INPUT_DPAD_RIGHT = FREESTICK_INPUT_DPAD_RIGHT,
		INPUT_LEFT_X = FREESTICK_INPUT_LEFT_X,
		INPUT_LEFT_Y = FREESTICK_INPUT_LEFT_Y,
		INPUT_RIGHT_X = FREESTICK_INPUT_RIGHT_X,
		INPUT_RIGHT_Y = FREESTICK_INPUT_RIGHT_Y,
		INPUT_X3 = FREESTICK_INPUT_X3,
		INPUT_Y3 = FREESTICK_INPUT_Y3,
		INPUT_LEFT_TRIGGER = FREESTICK_INPUT_LEFT_TRIGGER,
		INPUT_RIGHT_TRIGGER = FREESTICK_INPUT_RIGHT_TRIGGER,
		INPUT_UNKNOWN_BUTTON = FREESTICK_INPUT_UNKNOWN_BUTTON,
		INPUT_UNKNOWN_AXIS = FREESTICK_INPUT_UNKNOWN_AXIS,
		INPUT_UNKNOWN_DPAD = FREESTICK_INPUT_UNKNOWN_DPAD,
		INPUT_UNKNOWN = FREESTICK_INPUT_UNKNOWN,
		INPUT_COMBINED_TRIGGERS = FREESTICK_INPUT_COMBINED_TRIGGERS,
		INPUT_COMBINED_TRIGGERS_REVERSED = FREESTICK_INPUT_COMBINED_TRIGGERS_REVERSED,
		INPUT_LAST_VALUE_UP = FREESTICK_INPUT_LAST_VALUE_UP,
	};

	enum InputAction {
		ACTION_RELEASED = FREESTICK_ACTION_RELEASED,
		ACTION_PRESSED = FREESTICK_ACTION_PRESSED,
		ACTION_CHANGED = FREESTICK_ACTION_CHANGED,
	};

	enum MappingSource {
		MAPPING_NONE = FREESTICK_MAPPING_NONE,
		MAPPING_APPLICATION = FREESTICK_MAPPING_APPLICATION,
		MAPPING_BUILT_IN = FREESTICK_MAPPING_BUILT_IN,
		MAPPING_PLATFORM = FREESTICK_MAPPING_PLATFORM,
		MAPPING_PROVIDER = FREESTICK_MAPPING_PROVIDER,
		MAPPING_COMMUNITY = FREESTICK_MAPPING_COMMUNITY,
		MAPPING_AUTOMATIC = FREESTICK_MAPPING_AUTOMATIC,
	};

	enum InfoSource {
		SOURCE_UNKNOWN = FREESTICK_SOURCE_UNKNOWN,
		SOURCE_DEVICE = FREESTICK_SOURCE_DEVICE,
		SOURCE_PLATFORM = FREESTICK_SOURCE_PLATFORM,
		SOURCE_MAPPING = FREESTICK_SOURCE_MAPPING,
		SOURCE_OBSERVED = FREESTICK_SOURCE_OBSERVED,
		SOURCE_SUBSTITUTE = FREESTICK_SOURCE_SUBSTITUTE,
	};

	enum ElementKind {
		ELEMENT_UNKNOWN = FREESTICK_ELEMENT_UNKNOWN,
		ELEMENT_BUTTON = FREESTICK_ELEMENT_BUTTON,
		ELEMENT_AXIS = FREESTICK_ELEMENT_AXIS,
		ELEMENT_HAT = FREESTICK_ELEMENT_HAT,
		ELEMENT_TRIGGER = FREESTICK_ELEMENT_TRIGGER,
	};

	enum ControllerApi {
		API_UNKNOWN = FREESTICK_API_UNKNOWN,
		API_IOHID = FREESTICK_API_IOHID,
		API_GAME_CONTROLLER = FREESTICK_API_GAME_CONTROLLER,
		API_XINPUT = FREESTICK_API_XINPUT,
		API_DIRECTINPUT = FREESTICK_API_DIRECTINPUT,
		API_ANDROID = FREESTICK_API_ANDROID,
		API_WEBHID = FREESTICK_API_WEBHID,
		API_WEB_GAMEPAD = FREESTICK_API_WEB_GAMEPAD,
		API_HIDRAW = FREESTICK_API_HIDRAW,
		API_EVDEV = FREESTICK_API_EVDEV,
	};

	enum VibrationSupport {
		VIBRATION_STRENGTH = FREESTICK_VIBRATION_STRENGTH,
		VIBRATION_SEPARATE_MOTORS = FREESTICK_VIBRATION_SEPARATE_MOTORS,
		VIBRATION_DURATION = FREESTICK_VIBRATION_DURATION,
		VIBRATION_STOP = FREESTICK_VIBRATION_STOP,
	};

	FreeStick();
	~FreeStick() override;

	static godot::String get_core_version();

	void set_raw_input(bool p_enabled);
	bool is_raw_input() const { return raw_input; }
	void set_community_mappings(bool p_enabled);
	bool is_community_mappings() const { return community_mappings; }
	void set_automatic_mappings(bool p_enabled);
	bool is_automatic_mappings() const { return automatic_mappings; }

	bool is_running() const { return context != nullptr; }
	bool can_request_controller() const;
	godot::Error request_controller();
	godot::PackedInt32Array get_device_ids();
	godot::Dictionary get_controller(int64_t p_device_id);
	godot::TypedArray<godot::Dictionary> get_elements(int64_t p_device_id);
	bool is_pressed(int64_t p_device_id, ControllerInput p_input);
	double get_value(int64_t p_device_id, ControllerInput p_input);

	godot::Error add_button_mapping(int64_t p_vendor_id, int64_t p_product_id, int64_t p_element_id, ControllerInput p_input);
	godot::Error add_range_mapping(int64_t p_vendor_id, int64_t p_product_id, int64_t p_element_id, int64_t p_minimum,
			int64_t p_maximum, ControllerInput p_input, InputAction p_action);
	godot::Error remove_mappings(int64_t p_vendor_id, int64_t p_product_id);
	MappingSource get_mapping_source(int64_t p_vendor_id, int64_t p_product_id);
	int64_t load_community_mappings(const godot::String &p_text);

	godot::Error rumble(int64_t p_device_id);
	godot::Error vibrate(int64_t p_device_id, double p_weak, double p_strong, double p_duration);
	godot::Error stop_vibration(int64_t p_device_id);

protected:
	static void _bind_methods();
	void _notification(int p_what);

private:
	void start();
	void stop();
	void process_events();
	void report(const freestick_event &p_event);
	bool find_state(int64_t p_device_id, ControllerInput p_input, freestick_input_state &r_state);
	godot::String get_name_of(uint32_t p_device_id, uint32_t p_which);

	freestick_context *context = nullptr;
	bool raw_input = false;
	bool community_mappings = true;
	bool automatic_mappings = true;
};

VARIANT_ENUM_CAST(FreeStick::ControllerInput);
VARIANT_ENUM_CAST(FreeStick::InputAction);
VARIANT_ENUM_CAST(FreeStick::MappingSource);
VARIANT_ENUM_CAST(FreeStick::InfoSource);
VARIANT_ENUM_CAST(FreeStick::ElementKind);
VARIANT_ENUM_CAST(FreeStick::ControllerApi);
VARIANT_BITFIELD_CAST(FreeStick::VibrationSupport);
