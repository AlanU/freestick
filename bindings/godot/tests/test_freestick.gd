# Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
extends SceneTree
## Tests the FreeStick node with test controllers, which stand in for real
## ones, in the library built with FREESTICK_GODOT_TESTS=ON (from the
## FreeStick folder):
##
##     godot --headless --path bindings/godot/tests --import
##     godot --headless --path bindings/godot/tests --script test_freestick.gd
##
## Exits with 1 when a check fails.

const LOGITECH := 0x046d
const F310 := 0xc21d  # F310 in XInput mode, which FreeStick maps
const UNKNOWN_VENDOR := 0xf5f5
const UNKNOWN_PRODUCT := 0x0101
const BUTTON1 := 0x00090001
const BUTTON12 := 0x0009000c
const Z_AXIS := 0x00010032
const X_AXIS := 0x00010030

var freestick: FreeStick
var failures := 0
var checks := 0
var events: Array[Array] = []
var controllers: Object


func _initialize() -> void:
	run.call_deferred()


func run() -> void:
	controllers = ClassDB.instantiate("FreeStickTestControllers")
	for test: String in get_script().get_script_method_list().map(func(m: Dictionary) -> String: return m.name):
		if test.begins_with("test_"):
			events.clear()
			freestick = open()
			await call(test)
			if is_instance_valid(freestick):
				freestick.free()
	controllers.free()
	print("%d checks, %d failed" % [checks, failures])
	quit(1 if failures or not checks else 0)


func open(configure := Callable()) -> FreeStick:
	var node := FreeStick.new()
	# Each signal by its number of arguments.
	var signals := {"controller_connected": record1, "controller_disconnected": record1, "events_lost": record1,
			"input_pressed": record2, "input_released": record2, "input_moved": record3, "unmapped_input": record3,
			"raw_input_changed": record5}
	for name: String in signals:
		node.connect(name, signals[name].bind(name))
	if configure:
		configure.call(node)
	root.add_child(node)
	return node


func record1(a: Variant, name: String) -> void:
	events.append([name, a])


func record2(a: Variant, b: Variant, name: String) -> void:
	events.append([name, a, b])


func record3(a: Variant, b: Variant, c: Variant, name: String) -> void:
	events.append([name, a, b, c])


func record5(a: Variant, b: Variant, c: Variant, d: Variant, e: Variant, name: String) -> void:
	events.append([name, a, b, c, d, e])


func equal(actual: Variant, expected: Variant, what: String) -> void:
	checks += 1
	if actual != expected:
		failures += 1
		printerr("FAILED: %s: expected %s, got %s" % [what, expected, actual])


func frame() -> void:
	await process_frame
	await process_frame


func test_connection_and_input() -> void:
	var id: int = controllers.plug(LOGITECH, F310)
	await frame()
	equal(events, [["controller_connected", id]], "connected")
	equal(freestick.get_device_ids(), PackedInt32Array([id]), "device IDs")
	events.clear()
	equal(controllers.send(id, BUTTON1, 1), true, "send")
	await frame()
	equal(events.size(), 1, "one press")
	var input: int = events[0][2]
	equal(events[0], ["input_pressed", id, input], "pressed")
	equal(freestick.is_pressed(id, input), true, "is_pressed")
	equal(freestick.get_value(id, input), 1.0, "get_value")
	controllers.send(id, BUTTON1, 0)
	await frame()
	equal(events[1], ["input_released", id, input], "released")
	equal(freestick.is_pressed(id, input), false, "not pressed")
	equal(freestick.get_value(id, input), 0.0, "a released button's value")
	controllers.send(id, Z_AXIS, 255)
	await frame()
	equal(events.pop_back(), ["input_moved", id, FreeStick.INPUT_LEFT_TRIGGER, 1.0], "a pressed trigger")
	controllers.send(id, Z_AXIS, 0)
	await frame()
	equal(events.pop_back(), ["input_moved", id, FreeStick.INPUT_LEFT_TRIGGER, 0.0], "a resting trigger")
	controllers.unplug(id)
	await frame()
	equal(events[2], ["controller_disconnected", id], "disconnected")
	equal(freestick.get_device_ids().size(), 0, "no devices")


func test_paused() -> void:
	paused = true
	var id: int = controllers.plug(LOGITECH, F310)
	await frame()
	equal(events, [["controller_connected", id]], "connected while paused")
	paused = false
	controllers.unplug(id)


func test_controller_and_elements() -> void:
	var id: int = controllers.plug(LOGITECH, F310)
	var info := freestick.get_controller(id)
	equal([info.id, info.vendor_id, info.product_id], [id, LOGITECH, F310], "IDs")
	equal(info.mapping_source, FreeStick.MAPPING_BUILT_IN, "mapping source")
	equal(info.element_count, 4, "element count")
	equal(info.inputs is PackedInt32Array and info.inputs.size() > 0, true, "inputs")
	var elements := {}
	for element in freestick.get_elements(id):
		elements[element.id] = element
	equal(elements.size(), 4, "elements")
	equal([elements[X_AXIS].minimum, elements[X_AXIS].maximum], [-32768, 32767], "range")
	equal([elements[BUTTON1].label, elements[X_AXIS].label], ["Button 1", "X axis"], "labels")
	controllers.unplug(id)


func test_raw_input() -> void:
	var id: int = controllers.plug(LOGITECH, F310)
	await frame()
	var raw := func() -> Array: return events.filter(func(e: Array) -> bool: return e[0] == "raw_input_changed")
	freestick.raw_input = true
	controllers.send(id, Z_AXIS, 255)
	await frame()
	equal(raw.call(), [["raw_input_changed", id, Z_AXIS, 255, 0, 255]], "raw values")
	freestick.raw_input = false
	controllers.send(id, Z_AXIS, 0)
	await frame()
	equal(raw.call().size(), 1, "raw values off")
	controllers.unplug(id)


func test_mappings() -> void:
	var id: int = controllers.plug(UNKNOWN_VENDOR, UNKNOWN_PRODUCT)
	equal(freestick.get_mapping_source(UNKNOWN_VENDOR, UNKNOWN_PRODUCT), FreeStick.MAPPING_NONE, "no mapping")
	controllers.send(id, BUTTON1, 1)
	await frame()
	equal(events.back(), ["unmapped_input", id, BUTTON1, 1.0], "unmapped")
	equal(freestick.add_button_mapping(UNKNOWN_VENDOR, UNKNOWN_PRODUCT, BUTTON12, FreeStick.INPUT_START), OK, "button")
	equal(freestick.add_range_mapping(UNKNOWN_VENDOR, UNKNOWN_PRODUCT, X_AXIS, -32768, 32767, FreeStick.INPUT_LEFT_X),
			OK, "range")
	equal(freestick.get_mapping_source(UNKNOWN_VENDOR, UNKNOWN_PRODUCT), FreeStick.MAPPING_APPLICATION, "mapped")
	controllers.send(id, BUTTON12, 1)
	controllers.send(id, X_AXIS, 32767)
	await frame()
	# The value is not checked: FreeStick learns an axis's dead zone in the
	# first moments after it connects.
	equal(events.slice(-2).map(func(e: Array) -> Array: return e.slice(0, 3)),
			[["input_pressed", id, FreeStick.INPUT_START], ["input_moved", id, FreeStick.INPUT_LEFT_X]], "mapped input")
	equal(freestick.remove_mappings(UNKNOWN_VENDOR, UNKNOWN_PRODUCT), OK, "remove")
	equal(freestick.get_mapping_source(UNKNOWN_VENDOR, UNKNOWN_PRODUCT), FreeStick.MAPPING_NONE, "removed")
	controllers.unplug(id)


func test_community_mappings() -> void:
	var id: int = controllers.plug(UNKNOWN_VENDOR, UNKNOWN_PRODUCT)
	# A name outside ASCII: the C API counts bytes.
	var line := "03000000f5f500000101000000010000,Manette éàü,a:b1,b:b0,leftx:a0,platform:%s,\n" % {
		"macOS": "Mac OS X", "Windows": "Windows", "Linux": "Linux"}[OS.get_name()]
	equal(freestick.load_community_mappings(line), 1, "loaded")
	equal(freestick.get_mapping_source(UNKNOWN_VENDOR, UNKNOWN_PRODUCT), FreeStick.MAPPING_COMMUNITY, "community")
	equal(freestick.load_community_mappings("not a list"), 0, "not a list")
	equal(freestick.get_mapping_source(UNKNOWN_VENDOR, UNKNOWN_PRODUCT), FreeStick.MAPPING_COMMUNITY, "kept")
	freestick.free()
	freestick = open(func(node: FreeStick) -> void: node.community_mappings = false)
	equal(freestick.get_mapping_source(UNKNOWN_VENDOR, UNKNOWN_PRODUCT), FreeStick.MAPPING_NONE, "turned off")
	# Leave the library's shared test manager as it was found.
	freestick.free()
	freestick = open()
	freestick.load_community_mappings(line.replace("f5f5", "f4f4"))
	controllers.unplug(id)


func test_not_connected() -> void:
	equal(freestick.get_controller(12345), {}, "no controller")
	equal(freestick.get_controller(-1), {}, "negative ID")
	equal(freestick.get_controller(1 << 32), {}, "ID over 32 bits")
	equal(freestick.get_elements(12345), [], "no elements")
	equal(freestick.is_pressed(12345, FreeStick.INPUT_A), false, "not pressed")
	equal(freestick.vibrate(12345, 0.5, 0.5, 1.0), ERR_DOES_NOT_EXIST, "vibrate")


func test_leaving_the_tree() -> void:
	var id: int = controllers.plug(LOGITECH, F310)
	freestick.controller_connected.connect(func(_id: int) -> void: root.remove_child(freestick))
	controllers.send(id, BUTTON1, 1)
	await frame()
	equal(events, [["controller_connected", id]], "nothing after leaving")
	equal(freestick.is_running(), false, "stopped")
	equal(freestick.get_device_ids().size(), 0, "no devices outside the tree")
	events.clear()
	root.add_child(freestick)
	equal(freestick.is_running(), true, "started again")
	equal(freestick.get_device_ids(), PackedInt32Array([id]), "found again")
	await frame()
	equal(events, [["controller_connected", id]], "connected again")
	controllers.unplug(id)


func test_freed_in_a_signal() -> void:
	var id: int = controllers.plug(LOGITECH, F310)
	freestick.controller_connected.connect(func(_id: int) -> void: freestick.queue_free())
	controllers.send(id, BUTTON1, 1)
	await frame()
	equal(is_instance_valid(freestick), false, "freed")
	controllers.unplug(id)
