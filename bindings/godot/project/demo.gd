# Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
extends Control
## Shows every connected controller and what is pressed or moved on it.
## Press A (or Cross) to feel the controller vibrate.

@onready var controllers: FreeStick = $FreeStick
@onready var text: Label = $Text


func _ready() -> void:
	controllers.controller_connected.connect(_on_controller_connected)
	controllers.controller_disconnected.connect(func(id: int) -> void: print("Controller %d disconnected" % id))
	controllers.input_pressed.connect(_on_input_pressed)
	controllers.unmapped_input.connect(_on_unmapped_input)


func _process(_delta: float) -> void:
	var lines := PackedStringArray()
	for id in controllers.get_device_ids():
		var controller := controllers.get_controller(id)
		lines.append("%s (%04x:%04x)" % [controller.name, controller.vendor_id, controller.product_id])
		if controller.mapping_source >= FreeStick.MAPPING_COMMUNITY:
			lines.append("    Unverified mapping: some controls may be wrong")
		for input: FreeStick.ControllerInput in controller.inputs:
			var value := controllers.get_value(id, input)
			if controllers.is_pressed(id, input) or absf(value) > 0.1:
				lines.append("    %s  %.2f" % [input_name(input), value])
	text.text = "\n".join(lines) if lines else "Connect a controller."


func _on_controller_connected(id: int) -> void:
	print("Controller %d connected: %s" % [id, controllers.get_controller(id).name])


func _on_input_pressed(id: int, input: FreeStick.ControllerInput) -> void:
	print("Controller %d: %s" % [id, input_name(input)])
	if input == FreeStick.INPUT_A:
		controllers.vibrate(id, 0.3, 0.6, 0.25)


## A control FreeStick has no mapping for: a game can ask the player what it is
## and call add_button_mapping.
func _on_unmapped_input(id: int, element_id: int, value: float) -> void:
	print("Controller %d: control %08x has no mapping (%.2f)" % [id, element_id, value])


func input_name(input: FreeStick.ControllerInput) -> String:
	for constant in ClassDB.class_get_enum_constants("FreeStick", "ControllerInput"):
		if ClassDB.class_get_integer_constant("FreeStick", constant) == input:
			return constant.trim_prefix("INPUT_").capitalize()
	return "Input %d" % input
