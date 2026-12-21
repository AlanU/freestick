# Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
extends Control
## Shows what FreeStick knows about a controller and what is pressed or moved
## on it. The same script runs on every platform.

@onready var controllers: FreeStick = $FreeStick
@onready var chooser: OptionButton = $Layout/Bar/Chooser
@onready var allow_button: Button = $Layout/Bar/Allow
@onready var vibrate_button: Button = $Layout/Bar/Vibrate
@onready var message: Label = $Layout/Message
@onready var details: Label = $Layout/Columns/Details
@onready var inputs: Label = $Layout/Columns/Inputs


func _ready() -> void:
	controllers.controller_connected.connect(_on_controller_connected)
	controllers.controller_disconnected.connect(_on_controller_disconnected)
	controllers.input_pressed.connect(_on_input_pressed)
	controllers.unmapped_input.connect(_on_unmapped_input)
	controllers.controller_request_finished.connect(_on_controller_request_finished)
	chooser.item_selected.connect(func(_index: int) -> void: show_controller())
	allow_button.pressed.connect(_on_allow_pressed)
	vibrate_button.pressed.connect(func() -> void: controllers.vibrate(selected(), 0.3, 0.6, 0.25))
	# Browsers with WebHID can show the player a list of controllers to allow.
	allow_button.visible = controllers.can_request_controller()
	if OS.has_feature("web"):
		message.text = "Press a button on your controller: browsers show it to the page only then."
	show_controller()


func _process(_delta: float) -> void:
	var id := selected()
	var lines := PackedStringArray()
	for input: FreeStick.ControllerInput in controllers.get_controller(id).get("inputs", []):
		var value := controllers.get_value(id, input)
		if controllers.is_pressed(id, input) or absf(value) > 0.1:
			lines.append("%s  %.2f" % [enum_name("ControllerInput", input, "INPUT_"), value])
	inputs.text = "\n".join(lines)


## The chosen controller's ID, or -1.
func selected() -> int:
	return chooser.get_selected_id() if chooser.item_count > 0 else -1


func show_controller() -> void:
	var controller := controllers.get_controller(selected())
	vibrate_button.disabled = not controller.get("force_feedback", false)
	if controller.is_empty():
		details.text = "No controller."
		return
	var lines := PackedStringArray()
	if controller.vendor_id_source == FreeStick.SOURCE_UNKNOWN:
		lines.append("IDs: not reported")
	else:
		lines.append("IDs: %04x:%04x" % [controller.vendor_id, controller.product_id])
	lines.append("Read through: " + enum_name("ControllerApi", controller.api, "API_"))
	lines.append("Mapping: " + enum_name("MappingSource", controller.mapping_source, "MAPPING_"))
	if controller.mapping_source >= FreeStick.MAPPING_COMMUNITY:
		lines.append("    Unverified: some controls may be wrong")
	lines.append("%d buttons, %d axes, %d hats, %d triggers" % [controller.button_count, controller.axis_count,
			controller.hat_count, controller.trigger_count])
	lines.append("Vibration: " + ("yes" if controller.force_feedback else "no"))
	details.text = "\n".join(lines)


func _on_controller_connected(id: int) -> void:
	var controller := controllers.get_controller(id)
	print("Controller %d connected: %s" % [id, controller.name])
	chooser.add_item(controller.name if controller.name else "Controller %d" % id, id)
	message.text = ""
	show_controller()


func _on_controller_disconnected(id: int) -> void:
	print("Controller %d disconnected" % id)
	chooser.remove_item(chooser.get_item_index(id))
	if chooser.item_count > 0 and chooser.selected < 0:
		chooser.select(0)
	show_controller()


func _on_input_pressed(id: int, input: FreeStick.ControllerInput) -> void:
	print("Controller %d: %s" % [id, enum_name("ControllerInput", input, "INPUT_")])


## A control FreeStick has no mapping for: a game can ask the player what it is
## and call add_button_mapping.
func _on_unmapped_input(id: int, element_id: int, value: float) -> void:
	print("Controller %d: control %08x has no mapping (%.2f)" % [id, element_id, value])


## Call request_controller from a click or key press: browsers refuse otherwise.
func _on_allow_pressed() -> void:
	if controllers.request_controller() == OK:
		message.text = "Choose a controller in the browser's list."


func _on_controller_request_finished(count: int) -> void:
	print("Controllers allowed: %d" % count)
	message.text = "" if count > 0 else "No controller was allowed."


func enum_name(enum_type: String, value: int, prefix: String) -> String:
	for constant in ClassDB.class_get_enum_constants("FreeStick", enum_type):
		if ClassDB.class_get_integer_constant("FreeStick", constant) == value:
			return constant.trim_prefix(prefix).capitalize()
	return str(value)
