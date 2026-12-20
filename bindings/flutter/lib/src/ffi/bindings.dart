// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
//
// FFI declarations of the FreeStick C API (bindings/c/include/freestick_c.h,
// version 1.0). The struct layouts are checked by test/layout_test.dart and
// by static assertions in bindings/c/tests/freestick_c_tests.cpp.

import 'dart:ffi';

import 'package:ffi/ffi.dart';

final class FreestickOptions extends Struct {
  @Uint32()
  external int structSize;
  @Uint32()
  external int apiVersion;
  @Uint32()
  external int eventCapacity;
  @Uint32()
  external int rawInput;
  @Uint32()
  external int disabledFallbacks;
}

final class FreestickEvent extends Struct {
  @Uint64()
  external int sequence;
  @Int64()
  external int observedNs;
  @Int64()
  external int sourceTimeNs;
  @Uint32()
  external int type;
  @Uint32()
  external int deviceId;
  @Uint32()
  external int elementId;
  @Int32()
  external int input;
  @Uint32()
  external int action;
  @Float()
  external double value;
  @Float()
  external double previousValue;
  @Int32()
  external int rawValue;
  @Int32()
  external int rawMinimum;
  @Int32()
  external int rawMaximum;
  @Uint32()
  external int rawValueSource;
  @Uint32()
  external int sourceTime;
  @Uint32()
  external int sourceClock;
  @Uint32()
  external int sourceResolutionNs;
  @Uint32()
  external int lostCount;
  @Uint32()
  external int connection;
}

final class FreestickDeviceInfo extends Struct {
  @Uint32()
  external int structSize;
  @Uint32()
  external int deviceId;
  @Uint32()
  external int api;
  @Uint32()
  external int vendorId;
  @Uint32()
  external int productId;
  @Uint32()
  external int vendorIdSource;
  @Uint32()
  external int productIdSource;
  @Uint32()
  external int vendorNameSource;
  @Uint32()
  external int productNameSource;
  @Uint32()
  external int elementCount;
  @Uint32()
  external int buttonCount;
  @Uint32()
  external int axisCount;
  @Uint32()
  external int hatCount;
  @Uint32()
  external int triggerCount;
  @Uint32()
  external int unknownCount;
  @Uint32()
  external int elementsSource;
  @Uint32()
  external int inputCount;
  @Uint32()
  external int mappingSource;
  @Uint32()
  external int rawValueSource;
  @Uint32()
  external int forceFeedback;
  @Uint32()
  external int vibration;
  @Uint32()
  external int connection;
}

final class FreestickInputState extends Struct {
  @Uint64()
  external int sequence;
  @Int64()
  external int observedNs;
  @Int32()
  external int input;
  @Uint32()
  external int action;
  @Float()
  external double value;
  @Uint32()
  external int elementId;
}

const int elementMaxInputs = 8;

final class FreestickElementInfo extends Struct {
  @Uint32()
  external int elementId;
  @Uint32()
  external int kind;
  @Uint32()
  external int kindSource;
  @Int32()
  external int minimum;
  @Int32()
  external int maximum;
  @Uint32()
  external int rangeSource;
  @Uint32()
  external int usagePage;
  @Uint32()
  external int usage;
  @Uint32()
  external int usageSource;
  @Uint32()
  external int mappingSource;
  @Uint32()
  external int hasReportedValue;
  @Uint32()
  external int inputCount;
  @Array(elementMaxInputs)
  external Array<Int32> inputs;
}

/// The C API's functions in one loaded library.
class FreestickFunctions {
  FreestickFunctions(DynamicLibrary library)
      : apiVersion = library.lookupFunction<Uint32 Function(), int Function()>('freestick_api_version'),
        coreVersion = library.lookupFunction<Pointer<Utf8> Function(), Pointer<Utf8> Function()>(
            'freestick_core_version'),
        statusName = library.lookupFunction<Pointer<Utf8> Function(Int32), Pointer<Utf8> Function(int)>(
            'freestick_status_name'),
        nowNs = library.lookupFunction<Int64 Function(), int Function()>('freestick_now_ns'),
        create = library.lookupFunction<Int32 Function(Pointer<FreestickOptions>, Pointer<Pointer<Void>>),
            int Function(Pointer<FreestickOptions>, Pointer<Pointer<Void>>)>('freestick_create'),
        destroy = library.lookupFunction<Void Function(Pointer<Void>), void Function(Pointer<Void>)>(
            'freestick_destroy'),
        destroyAll = library.lookupFunction<Uint32 Function(), int Function()>('freestick_destroy_all'),
        update = library.lookupFunction<Int32 Function(Pointer<Void>), int Function(Pointer<Void>)>(
            'freestick_update'),
        lastError = library.lookupFunction<Pointer<Utf8> Function(Pointer<Void>),
            Pointer<Utf8> Function(Pointer<Void>)>('freestick_last_error'),
        readEvents = library.lookupFunction<
            Int32 Function(Pointer<Void>, Pointer<FreestickEvent>, Uint32, Uint32, Pointer<Uint32>),
            int Function(Pointer<Void>, Pointer<FreestickEvent>, int, int, Pointer<Uint32>)>('freestick_read_events'),
        setRawInput = library.lookupFunction<Int32 Function(Pointer<Void>, Uint32), int Function(Pointer<Void>, int)>(
            'freestick_set_raw_input'),
        getDeviceIds = library.lookupFunction<Int32 Function(Pointer<Void>, Pointer<Uint32>, Uint32, Pointer<Uint32>),
            int Function(Pointer<Void>, Pointer<Uint32>, int, Pointer<Uint32>)>('freestick_get_device_ids'),
        getDeviceInfo = library.lookupFunction<Int32 Function(Pointer<Void>, Uint32, Pointer<FreestickDeviceInfo>),
            int Function(Pointer<Void>, int, Pointer<FreestickDeviceInfo>)>('freestick_get_device_info'),
        getDeviceName = library.lookupFunction<
            Int32 Function(Pointer<Void>, Uint32, Uint32, Pointer<Utf8>, Uint32, Pointer<Uint32>),
            int Function(Pointer<Void>, int, int, Pointer<Utf8>, int, Pointer<Uint32>)>('freestick_get_device_name'),
        getDeviceInputs = library.lookupFunction<
            Int32 Function(Pointer<Void>, Uint32, Pointer<Int32>, Uint32, Pointer<Uint32>),
            int Function(Pointer<Void>, int, Pointer<Int32>, int, Pointer<Uint32>)>('freestick_get_device_inputs'),
        getInputStates = library.lookupFunction<
            Int32 Function(Pointer<Void>, Uint32, Pointer<FreestickInputState>, Uint32, Uint32, Pointer<Uint32>),
            int Function(Pointer<Void>, int, Pointer<FreestickInputState>, int, int, Pointer<Uint32>)>(
            'freestick_get_input_states'),
        getElements = library.lookupFunction<
            Int32 Function(Pointer<Void>, Uint32, Pointer<FreestickElementInfo>, Uint32, Uint32, Pointer<Uint32>),
            int Function(Pointer<Void>, int, Pointer<FreestickElementInfo>, int, int, Pointer<Uint32>)>(
            'freestick_get_elements'),
        addButtonMapping = library.lookupFunction<Int32 Function(Pointer<Void>, Uint32, Uint32, Uint32, Int32),
            int Function(Pointer<Void>, int, int, int, int)>('freestick_add_button_mapping'),
        addRangeMapping = library.lookupFunction<
            Int32 Function(Pointer<Void>, Uint32, Uint32, Uint32, Int32, Int32, Int32, Uint32),
            int Function(Pointer<Void>, int, int, int, int, int, int, int)>('freestick_add_range_mapping'),
        removeMappings = library.lookupFunction<Int32 Function(Pointer<Void>, Uint32, Uint32),
            int Function(Pointer<Void>, int, int)>('freestick_remove_mappings'),
        getMappingSource = library.lookupFunction<Int32 Function(Pointer<Void>, Uint32, Uint32, Pointer<Uint32>),
            int Function(Pointer<Void>, int, int, Pointer<Uint32>)>('freestick_get_mapping_source'),
        loadCommunityMappings = library.lookupFunction<
            Int32 Function(Pointer<Void>, Pointer<Utf8>, Uint32, Pointer<Uint32>),
            int Function(Pointer<Void>, Pointer<Utf8>, int, Pointer<Uint32>)>('freestick_load_community_mappings'),
        elementLabel = library.lookupFunction<
            Int32 Function(Uint32, Uint32, Pointer<Utf8>, Uint32, Pointer<Uint32>),
            int Function(int, int, Pointer<Utf8>, int, Pointer<Uint32>)>('freestick_element_label'),
        rumble = library.lookupFunction<Int32 Function(Pointer<Void>, Uint32), int Function(Pointer<Void>, int)>(
            'freestick_rumble'),
        vibrate = library.lookupFunction<Int32 Function(Pointer<Void>, Uint32, Float, Float, Uint32),
            int Function(Pointer<Void>, int, double, double, int)>('freestick_vibrate'),
        stopVibration = library.lookupFunction<Int32 Function(Pointer<Void>, Uint32), int Function(Pointer<Void>, int)>(
            'freestick_stop_vibration');

  final int Function() apiVersion;
  final Pointer<Utf8> Function() coreVersion;
  final Pointer<Utf8> Function(int) statusName;
  final int Function() nowNs;
  final int Function(Pointer<FreestickOptions>, Pointer<Pointer<Void>>) create;
  final void Function(Pointer<Void>) destroy;
  final int Function() destroyAll;
  final int Function(Pointer<Void>) update;
  final Pointer<Utf8> Function(Pointer<Void>) lastError;
  final int Function(Pointer<Void>, Pointer<FreestickEvent>, int, int, Pointer<Uint32>) readEvents;
  final int Function(Pointer<Void>, int) setRawInput;
  final int Function(Pointer<Void>, Pointer<Uint32>, int, Pointer<Uint32>) getDeviceIds;
  final int Function(Pointer<Void>, int, Pointer<FreestickDeviceInfo>) getDeviceInfo;
  final int Function(Pointer<Void>, int, int, Pointer<Utf8>, int, Pointer<Uint32>) getDeviceName;
  final int Function(Pointer<Void>, int, Pointer<Int32>, int, Pointer<Uint32>) getDeviceInputs;
  final int Function(Pointer<Void>, int, Pointer<FreestickElementInfo>, int, int, Pointer<Uint32>) getElements;
  final int Function(Pointer<Void>, int, Pointer<FreestickInputState>, int, int, Pointer<Uint32>) getInputStates;
  final int Function(Pointer<Void>, int, int, int, int) addButtonMapping;
  final int Function(Pointer<Void>, int, int, int, int, int, int, int) addRangeMapping;
  final int Function(Pointer<Void>, int, int) removeMappings;
  final int Function(Pointer<Void>, int, int, Pointer<Uint32>) getMappingSource;
  final int Function(Pointer<Void>, Pointer<Utf8>, int, Pointer<Uint32>) loadCommunityMappings;
  final int Function(int, int, Pointer<Utf8>, int, Pointer<Uint32>) elementLabel;
  final int Function(Pointer<Void>, int) rumble;
  final int Function(Pointer<Void>, int, double, double, int) vibrate;
  final int Function(Pointer<Void>, int) stopVibration;
}
