// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).

#include "test_controllers.h"

#include <freestick_c.h>
#include <godot_cpp/core/class_db.hpp>

using namespace godot;

// bindings/c/tests/freestick_c_test_hooks.cpp
extern "C" {
uint32_t freestick_test_connect(uint32_t vendor_id, uint32_t product_id);
int32_t freestick_test_send(uint32_t device_id, uint32_t element_id, int32_t value);
void freestick_test_disconnect(uint32_t device_id);
}

int64_t FreeStickTestControllers::plug(int64_t p_vendor_id, int64_t p_product_id) {
	return freestick_test_connect(static_cast<uint32_t>(p_vendor_id), static_cast<uint32_t>(p_product_id));
}

bool FreeStickTestControllers::send(int64_t p_device_id, int64_t p_element_id, int64_t p_value) {
	return freestick_test_send(static_cast<uint32_t>(p_device_id), static_cast<uint32_t>(p_element_id),
				   static_cast<int32_t>(p_value)) != 0;
}

void FreeStickTestControllers::unplug(int64_t p_device_id) {
	freestick_test_disconnect(static_cast<uint32_t>(p_device_id));
}

void FreeStickTestControllers::_bind_methods() {
	ClassDB::bind_static_method("FreeStickTestControllers", D_METHOD("plug", "vendor_id", "product_id"),
			&FreeStickTestControllers::plug);
	ClassDB::bind_static_method("FreeStickTestControllers", D_METHOD("send", "device_id", "element_id", "value"),
			&FreeStickTestControllers::send);
	ClassDB::bind_static_method("FreeStickTestControllers", D_METHOD("unplug", "device_id"), &FreeStickTestControllers::unplug);
}
