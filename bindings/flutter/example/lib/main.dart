// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
//
// FreeStick for Flutter example: lists the connected controllers and shows
// what FreeStick reports for each one: identification, capabilities, and the
// live state of its buttons, axes and triggers.

import 'package:flutter/scheduler.dart';
import 'package:freestick/freestick.dart';
import 'package:material_ui/material_ui.dart';

void main() {
  runApp(const ExampleApp());
}

class ExampleApp extends StatelessWidget {
  const ExampleApp({super.key});

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'FreeStick example',
      theme: ThemeData(colorScheme: ColorScheme.fromSeed(seedColor: Colors.teal)),
      home: const ControllersPage(),
    );
  }
}

/// What the page knows about one controller.
class Controller {
  Controller(this.info);

  ControllerInfo info;
  final Map<ControllerInput, double> values = {};
  int unmappedEvents = 0;
}

class ControllersPage extends StatefulWidget {
  const ControllersPage({super.key});

  @override
  State<ControllersPage> createState() => _ControllersPageState();
}

class _ControllersPageState extends State<ControllersPage> with SingleTickerProviderStateMixin {
  FreeStick? _freestick;
  Object? _error;
  late final Ticker _ticker = createTicker(_poll);
  final Map<int, Controller> _controllers = {};
  int _lostEvents = 0;

  @override
  void initState() {
    super.initState();
    _open();
  }

  Future<void> _open() async {
    try {
      final freestick = await FreeStick.open();
      if (!mounted) {
        await freestick.close();
        return;
      }
      setState(() => _freestick = freestick);
      _ticker.start();
    } on FreeStickException catch (error) {
      setState(() => _error = error);
    }
  }

  /// Once per frame: let FreeStick read input, then apply its events.
  void _poll(Duration _) {
    final freestick = _freestick;
    if (freestick == null) return;
    freestick.update();
    final events = freestick.readEvents();
    if (events.isEmpty) return;
    setState(() {
      for (final event in events) {
        switch (event) {
          case ControllerConnected(:final deviceId):
            final info = freestick.controller(deviceId);
            if (info != null) _controllers[deviceId] = Controller(info);
          case ControllerDisconnected(:final deviceId):
            _controllers.remove(deviceId);
          case InputChanged(:final deviceId, :final input, :final value, :final mapped):
            final controller = _controllers[deviceId];
            if (controller == null) break;
            if (mapped) {
              controller.values[input] = value;
            } else {
              controller.unmappedEvents++;
            }
          case RawInput():
            break; // raw input is off by default (FreeStick.open(rawInput: true))
          case EventsLost(:final count):
            _lostEvents += count;
        }
      }
    });
  }

  Future<void> _requestDevices() async {
    final granted = await _freestick!.requestDevices();
    if (!mounted) return;
    ScaffoldMessenger.of(context)
        .showSnackBar(SnackBar(content: Text(granted == 0 ? 'No controller chosen' : '$granted chosen')));
  }

  @override
  void dispose() {
    _ticker.dispose();
    _freestick?.close();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final freestick = _freestick;
    return Scaffold(
      appBar: AppBar(
        title: const Text('FreeStick example'),
        actions: [
          if (freestick != null && freestick.canRequestDevices)
            TextButton(onPressed: _requestDevices, child: const Text('Add controller (WebHID)')),
        ],
      ),
      body: switch ((freestick, _error)) {
        (_, final Object error) => Center(child: Text('FreeStick could not start:\n$error')),
        (null, _) => const Center(child: CircularProgressIndicator()),
        (final FreeStick freestick, _) => _controllers.isEmpty
            ? Center(child: Text(_waitingText(freestick), textAlign: TextAlign.center))
            : ListView(
                padding: const EdgeInsets.all(12),
                children: [
                  Text('FreeStick ${freestick.coreVersion}'
                      '${_lostEvents > 0 ? ' · $_lostEvents events lost' : ''}'),
                  for (final controller in _controllers.values)
                    ControllerCard(controller: controller, freestick: freestick),
                ],
              ),
      },
    );
  }

  String _waitingText(FreeStick freestick) {
    final buffer = StringBuffer('FreeStick ${freestick.coreVersion}: no controller connected.');
    if (freestick.canRequestDevices) {
      buffer.write('\nPress a button on a controller, or use "Add controller (WebHID)" for full details.');
    } else {
      // Browsers without WebHID (and the Gamepad API path in every browser)
      // report a controller only after one of its buttons is pressed.
      buffer.write('\nConnect a controller. In a browser, press one of its buttons.');
    }
    return buffer.toString();
  }
}

class ControllerCard extends StatelessWidget {
  const ControllerCard({super.key, required this.controller, required this.freestick});

  final Controller controller;
  final FreeStick freestick;

  String _id(int value, InfoSource source) =>
      source == InfoSource.unknown ? 'unknown' : '0x${value.toRadixString(16).padLeft(4, '0')} (${source.name})';

  @override
  Widget build(BuildContext context) {
    final info = controller.info;
    final theme = Theme.of(context);
    final buttons = info.inputs.where((input) => input.isButton || input.isDpad).toList();
    final ranges = info.inputs.where((input) => input.isAxis || input.isTrigger).toList();
    return Card(
      margin: const EdgeInsets.symmetric(vertical: 8),
      child: Padding(
        padding: const EdgeInsets.all(12),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Text(info.name.isEmpty ? 'Controller ${info.id}' : info.name, style: theme.textTheme.titleMedium),
            const SizedBox(height: 4),
            // Identification: where each value comes from matters, since
            // some platforms hide or replace the real IDs.
            Text('Read through ${info.api.label} · vendor ${_id(info.vendorId, info.vendorIdSource)}'
                ' · product ${_id(info.productId, info.productIdSource)}'),
            Text('${info.buttonCount} buttons, ${info.axisCount} axes, ${info.hatCount} hats, '
                '${info.triggerCount} triggers (${info.elementsSource.name})'
                ' · mapping: ${info.mappingSource.name}'
                ' · raw values: ${info.rawValueSource == InfoSource.unknown ? 'not reported' : info.rawValueSource.name}'),
            if (controller.unmappedEvents > 0) Text('${controller.unmappedEvents} input events from unmapped elements'),
            const SizedBox(height: 8),
            Wrap(
              spacing: 6,
              runSpacing: 6,
              children: [
                for (final input in buttons)
                  Chip(
                    label: Text(input.name),
                    backgroundColor: (controller.values[input] ?? 0) > 0.5 ? theme.colorScheme.primaryContainer : null,
                  ),
              ],
            ),
            const SizedBox(height: 8),
            for (final input in ranges)
              Row(
                children: [
                  SizedBox(width: 110, child: Text(input.name)),
                  Expanded(
                    // Sticks are -1 to 1, triggers 0 to 1.
                    child: LinearProgressIndicator(
                      value: input == ControllerInput.leftTrigger || input == ControllerInput.rightTrigger
                          ? controller.values[input] ?? 0
                          : ((controller.values[input] ?? 0) + 1) / 2,
                    ),
                  ),
                  SizedBox(
                      width: 56,
                      child: Text((controller.values[input] ?? 0).toStringAsFixed(2), textAlign: TextAlign.end)),
                ],
              ),
            if (info.vibration.any || info.forceFeedback)
              Align(
                alignment: Alignment.centerLeft,
                child: TextButton(
                  onPressed: () => info.vibration.strength
                      ? freestick.vibrate(info.id, weak: 0.5, strong: 0.5, duration: const Duration(milliseconds: 300))
                      : freestick.rumble(info.id),
                  child: const Text('Rumble'),
                ),
              ),
          ],
        ),
      ),
    );
  }
}
