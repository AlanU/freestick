// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
@TestOn('vm')
library;

import 'dart:ffi';

import 'package:freestick/src/ffi/bindings.dart';
import 'package:flutter_test/flutter_test.dart';

void main() {
  // The same sizes as the static assertions in bindings/c/tests: the web
  // backend reads the structs at these offsets too.
  test('struct sizes match the C API', () {
    expect(sizeOf<FreestickOptions>(), 20);
    expect(sizeOf<FreestickEvent>(), 88);
    expect(sizeOf<FreestickDeviceInfo>(), 88);
    expect(sizeOf<FreestickElementInfo>(), 80);
    expect(sizeOf<FreestickInputState>(), 32);
  });
}
