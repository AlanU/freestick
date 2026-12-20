// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).

#include "freestick_node.h"
#ifdef FREESTICK_GODOT_TESTS
#include "test_controllers.h"
#endif

#include <gdextension_interface.h>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/godot.hpp>

using namespace godot;

namespace {

void initialize(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
	GDREGISTER_CLASS(FreeStick);
#ifdef FREESTICK_GODOT_TESTS
	GDREGISTER_CLASS(FreeStickTestControllers);
#endif
}

void uninitialize(ModuleInitializationLevel) {}

} // namespace

extern "C" GDExtensionBool GDE_EXPORT freestick_godot_init(GDExtensionInterfaceGetProcAddress p_get_proc_address,
		GDExtensionClassLibraryPtr p_library, GDExtensionInitialization *r_initialization) {
	GDExtensionBinding::InitObject init(p_get_proc_address, p_library, r_initialization);
	init.register_initializer(initialize);
	init.register_terminator(uninitialize);
	init.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);
	return init.init();
}
