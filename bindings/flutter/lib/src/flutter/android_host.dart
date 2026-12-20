// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).

import 'package:flutter/services.dart';

import '../core/backend.dart';
import '../core/models.dart';

/// Android: after FreeStick is created, asks the plugin (FreeStickPlugin) to
/// watch for controllers and forward their input. Registered by Flutter.
class FreeStickAndroidHost extends FreeStickHost {
  static const _channel = MethodChannel('org.freestick/flutter');

  static void registerWith() {
    FreeStickHost.current = FreeStickAndroidHost();
  }

  @override
  Future<void> attach() async {
    try {
      await _channel.invokeMethod<void>('attach');
    } on PlatformException catch (error) {
      throw FreeStickException(FreeStickException.unavailable, error.message ?? error.code);
    } on MissingPluginException {
      // Used outside a Flutter app with the plugin: nothing forwards input.
    }
  }

  @override
  Future<void> detach() async {
    try {
      await _channel.invokeMethod<void>('detach');
    } on MissingPluginException {
      // See attach.
    }
  }
}
