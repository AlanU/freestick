// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).

export 'backend_unavailable.dart'
    if (dart.library.ffi) '../ffi/ffi_backend.dart'
    if (dart.library.js_interop) '../web/web_backend.dart';
