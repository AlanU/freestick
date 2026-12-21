# Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
@tool
extends EditorPlugin
## Adds FreeStick's Android library, which passes controller input on to
## FreeStick, to Android exports that use Gradle.

var export_plugin := AndroidExportPlugin.new()


func _enter_tree() -> void:
	add_export_plugin(export_plugin)


func _exit_tree() -> void:
	remove_export_plugin(export_plugin)


class AndroidExportPlugin extends EditorExportPlugin:
	func _get_name() -> String:
		return "FreeStick"

	func _supports_platform(platform: EditorExportPlatform) -> bool:
		return platform is EditorExportPlatformAndroid

	func _get_android_libraries(_platform: EditorExportPlatform, _debug: bool) -> PackedStringArray:
		return PackedStringArray(["freestick/bin/android/freestick.aar"]) # below res://addons
