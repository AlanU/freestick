# Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
extends SceneTree
## Starts FreeStick with the real controller backends and lists the
## controllers it finds; exits with 1 if it cannot start:
##
##     godot --headless --path bindings/godot/project --script check.gd


func _initialize() -> void:
	run.call_deferred()


func run() -> void:
	var freestick := FreeStick.new()
	root.add_child(freestick)
	if not freestick.is_running():
		quit(1)
		return
	for i in 30:
		await process_frame
	print("FreeStick %s, %d controllers" % [FreeStick.get_core_version(), freestick.get_device_ids().size()])
	for id in freestick.get_device_ids():
		print("  %s" % freestick.get_controller(id).name)
	freestick.free()
	quit(0)
