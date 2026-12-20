// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).

import 'package:flutter_test/flutter_test.dart';
import 'package:freestick_example/main.dart';

void main() {
  testWidgets('shows a message when FreeStick cannot be loaded', (tester) async {
    // Widget tests run without the FreeStick native library.
    await tester.pumpWidget(const ExampleApp());
    await tester.pumpAndSettle();
    expect(find.textContaining('FreeStick'), findsWidgets);
  });
}
