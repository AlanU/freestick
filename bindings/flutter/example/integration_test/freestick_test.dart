// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
//
// Runs on a device or desktop (flutter test integration_test -d macos): opens
// the real FreeStick library and checks what it reports without a
// controller. Connected controllers are listed but not required.

import 'package:flutter_test/flutter_test.dart';
import 'package:freestick/freestick.dart';
import 'package:integration_test/integration_test.dart';

void main() {
  IntegrationTestWidgetsFlutterBinding.ensureInitialized();

  testWidgets('FreeStick opens, reports and closes', (tester) async {
    final freestick = await FreeStick.open(eventCapacity: 64);
    expect(freestick.apiVersion >> 16, 1);
    expect(freestick.coreVersion, isNotEmpty);
    final before = freestick.nowNanoseconds();
    freestick.update();
    final events = freestick.readEvents();
    expect(freestick.nowNanoseconds(), greaterThanOrEqualTo(before));
    for (final id in freestick.deviceIds) {
      final info = freestick.controller(id);
      expect(info, isNotNull);
      // ignore: avoid_print
      print('controller $id: ${info!.name} via ${info.api.label}, ${freestick.elements(id).length} elements');
    }
    expect(events.whereType<EventsLost>(), isEmpty);
    expect(freestick.controller(0x7fffffff), isNull);
    expect(() => freestick.rumble(0x7fffffff), throwsA(isA<FreeStickException>()));
    await freestick.close();
    expect(freestick.isClosed, isTrue);
    expect(freestick.update, throwsStateError);
  });
}
