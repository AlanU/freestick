// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).

import 'package:flutter_web_plugins/flutter_web_plugins.dart';

/// The web needs no registration: FreeStick.open loads the browser module
/// (see FreeStick.webModuleUrl). This class declares web support to Flutter.
class FreeStickWebPlugin {
  static void registerWith(Registrar registrar) {}
}
