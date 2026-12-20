// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).

using System.Reflection;
using System.Runtime.InteropServices;

namespace FreeStick;

/// <summary>The C API (bindings/c/include/freestick_c.h). Every type is blittable.</summary>
internal static unsafe class Native
{
    /// <summary>The C API version this package was written for.</summary>
    internal const uint ApiVersion = 0x010000;
    internal const int ElementMaxInputs = 8;
    private const string Library = "freestick_c";

    [StructLayout(LayoutKind.Sequential)]
    internal struct Options
    {
        public uint StructSize, ApiVersion, EventCapacity, RawInput, DisabledFallbacks;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct DeviceInfo
    {
        public uint StructSize, DeviceId, Api, VendorId, ProductId, VendorIdSource, ProductIdSource, VendorNameSource,
            ProductNameSource, ElementCount, ButtonCount, AxisCount, HatCount, TriggerCount, UnknownCount,
            ElementsSource, InputCount, MappingSource, RawValueSource, ForceFeedback, Vibration, Connection;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct Element
    {
        public uint ElementId, Kind, KindSource;
        public int Minimum, Maximum;
        public uint RangeSource, UsagePage, Usage, UsageSource, MappingSource, HasReportedValue, InputCount;
        public fixed int Inputs[ElementMaxInputs];
    }

    static Native() => NativeLibrary.SetDllImportResolver(typeof(Native).Assembly, Resolve);

    // FREESTICK_C_LIBRARY names a separately built library; otherwise the
    // runtime finds the one in the package (runtimes/<platform>/native).
    private static IntPtr Resolve(string name, Assembly assembly, DllImportSearchPath? searchPath)
    {
        var path = Environment.GetEnvironmentVariable("FREESTICK_C_LIBRARY");
        return name == Library && !string.IsNullOrEmpty(path) ? NativeLibrary.Load(path) : IntPtr.Zero;
    }

    private const CallingConvention C = CallingConvention.Cdecl;

    [DllImport(Library, CallingConvention = C)] internal static extern uint freestick_api_version();
    [DllImport(Library, CallingConvention = C)] internal static extern byte* freestick_core_version();
    [DllImport(Library, CallingConvention = C)] internal static extern byte* freestick_status_name(int status);
    [DllImport(Library, CallingConvention = C)] internal static extern long freestick_now_ns();
    [DllImport(Library, CallingConvention = C)] internal static extern int freestick_create(Options* options, IntPtr* context);
    [DllImport(Library, CallingConvention = C)] internal static extern void freestick_destroy(IntPtr context);
    [DllImport(Library, CallingConvention = C)] internal static extern int freestick_update(IntPtr context);
    [DllImport(Library, CallingConvention = C)] internal static extern int freestick_wait(IntPtr context, uint timeoutMs, uint* count);
    [DllImport(Library, CallingConvention = C)] internal static extern byte* freestick_last_error(IntPtr context);
    [DllImport(Library, CallingConvention = C)]
    internal static extern int freestick_read_events(IntPtr context, ControllerEvent* events, uint capacity, uint eventSize, uint* count);
    [DllImport(Library, CallingConvention = C)] internal static extern int freestick_set_raw_input(IntPtr context, uint enabled);
    [DllImport(Library, CallingConvention = C)]
    internal static extern int freestick_get_device_ids(IntPtr context, uint* ids, uint capacity, uint* count);
    [DllImport(Library, CallingConvention = C)]
    internal static extern int freestick_get_device_info(IntPtr context, uint deviceId, DeviceInfo* info);
    [DllImport(Library, CallingConvention = C)]
    internal static extern int freestick_get_device_name(IntPtr context, uint deviceId, uint which, byte* buffer, uint capacity, uint* length);
    [DllImport(Library, CallingConvention = C)]
    internal static extern int freestick_get_device_inputs(IntPtr context, uint deviceId, ControllerInput* inputs, uint capacity, uint* count);
    [DllImport(Library, CallingConvention = C)]
    internal static extern int freestick_get_elements(IntPtr context, uint deviceId, Element* elements, uint capacity, uint elementSize, uint* count);
    [DllImport(Library, CallingConvention = C)]
    internal static extern int freestick_element_label(uint usagePage, uint usage, byte* buffer, uint capacity, uint* length);
    [DllImport(Library, CallingConvention = C)]
    internal static extern int freestick_get_input_states(IntPtr context, uint deviceId, InputState* states, uint capacity, uint stateSize, uint* count);
    [DllImport(Library, CallingConvention = C)]
    internal static extern int freestick_add_button_mapping(IntPtr context, uint vendorId, uint productId, uint elementId, int input);
    [DllImport(Library, CallingConvention = C)]
    internal static extern int freestick_add_range_mapping(IntPtr context, uint vendorId, uint productId, uint elementId, int minimum, int maximum, int input, uint action);
    [DllImport(Library, CallingConvention = C)]
    internal static extern int freestick_remove_mappings(IntPtr context, uint vendorId, uint productId);
    [DllImport(Library, CallingConvention = C)]
    internal static extern int freestick_get_mapping_source(IntPtr context, uint vendorId, uint productId, uint* source);
    [DllImport(Library, CallingConvention = C)]
    internal static extern int freestick_load_community_mappings(IntPtr context, byte* text, uint length, uint* count);
    [DllImport(Library, CallingConvention = C)] internal static extern int freestick_rumble(IntPtr context, uint deviceId);
    [DllImport(Library, CallingConvention = C)]
    internal static extern int freestick_vibrate(IntPtr context, uint deviceId, float weak, float strong, uint durationMs);
    [DllImport(Library, CallingConvention = C)] internal static extern int freestick_stop_vibration(IntPtr context, uint deviceId);
}
