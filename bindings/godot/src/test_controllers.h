// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).

#pragma once

#include <godot_cpp/classes/object.hpp>

// Drives the C API's test controllers from GDScript. Only in libraries built
// with FREESTICK_GODOT_TESTS.
class FreeStickTestControllers : public godot::Object {
	GDCLASS(FreeStickTestControllers, godot::Object)

public:
	static int64_t plug(int64_t p_vendor_id, int64_t p_product_id);
	static bool send(int64_t p_device_id, int64_t p_element_id, int64_t p_value);
	static void unplug(int64_t p_device_id);

protected:
	static void _bind_methods();
};
