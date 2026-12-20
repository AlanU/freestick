// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
@TestOn('vm')
library;

import 'dart:io';

import 'package:flutter_test/flutter_test.dart';

/// Every library lib/freestick.dart reaches through imports and exports,
/// conditional ones included.
Set<String> reachable(String start) {
  final seen = <String>{};
  final pending = [File(start).absolute.path];
  final directive = RegExp(r'''^\s*(?:import|export)\s+'([^']+)'((?:\s+if\s*\([^)]*\)\s*'[^']+')*)''', multiLine: true);
  final conditional = RegExp(r"if\s*\([^)]*\)\s*'([^']+)'");
  while (pending.isNotEmpty) {
    final path = pending.removeLast();
    if (!seen.add(path)) continue;
    final source = File(path).readAsStringSync();
    for (final match in directive.allMatches(source)) {
      final uris = [match.group(1)!, for (final c in conditional.allMatches(match.group(2) ?? '')) c.group(1)!];
      for (final uri in uris) {
        if (uri.startsWith('dart:') || uri.startsWith('package:')) {
          seen.add(uri);
        } else {
          pending.add(File(path).parent.uri.resolve(uri).toFilePath());
        }
      }
    }
  }
  return seen;
}

void main() {
  // The general API must stay usable from plain Dart (a future freestick_dart
  // package): only the plugin registration files use Flutter.
  test('lib/freestick.dart does not depend on Flutter', () {
    final libraries = reachable('lib/freestick.dart');
    expect(libraries.where((uri) => uri.startsWith('package:flutter')), isEmpty);
    expect(libraries.where((uri) => uri.contains('/src/flutter/')), isEmpty);
    expect(libraries, contains('dart:ffi'));
    expect(libraries, contains('dart:js_interop'));
  });
}
