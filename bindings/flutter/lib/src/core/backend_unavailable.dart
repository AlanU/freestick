// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).

import 'backend.dart';
import 'models.dart';

Future<int> closeLeftoverContexts() async => 0;

Future<FreeStickBackend> createFreeStickBackend(
        {required int eventCapacity, required bool rawInput, required int disabledFallbacks}) =>
    Future.error(const FreeStickException(FreeStickException.unavailable, 'FreeStick is not available on this platform'));
