// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).

using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text;

namespace FreeStick;

/// <summary>The game controllers connected to this computer.</summary>
/// <remarks>
/// <para>Call <see cref="Update"/> regularly (once per frame is typical) and read what happened with
/// <see cref="ReadEvents(Span{ControllerEvent})"/>. Programs without a loop of their own call <see cref="Wait"/> in
/// place of <see cref="Update"/>.</para>
/// <para>A context belongs to the thread that created it, which must be the main thread on macOS; calls from another
/// thread throw <see cref="FreeStickException"/> with <see cref="FreeStickStatus.WrongThread"/>. In a console program,
/// code after an <c>await</c> runs on another thread. Dispose the context on its thread: it has no finalizer, as
/// finalizers run on another one.</para>
/// </remarks>
public sealed unsafe class FreeStickContext : IDisposable
{
    internal delegate int CreateFunction(Native.Options* options, IntPtr* context);

    private readonly int _thread = Environment.CurrentManagedThreadId;
    private IntPtr _context;
    private bool _rawInput;

    /// <summary>Starts FreeStick.</summary>
    /// <param name="options">Null for the defaults.</param>
    /// <exception cref="FreeStickException">FreeStick could not start.</exception>
    public FreeStickContext(FreeStickOptions? options = null) : this(options, Native.freestick_create) { }

    /// <summary>The tests create contexts around test controllers.</summary>
    internal FreeStickContext(FreeStickOptions? options, CreateFunction create)
    {
        options ??= new FreeStickOptions();
        ArgumentOutOfRangeException.ThrowIfLessThan(options.EventCapacity, 1, nameof(options));
        CheckLibrary();
        var native = new Native.Options
        {
            StructSize = (uint)sizeof(Native.Options),
            ApiVersion = Native.ApiVersion,
            EventCapacity = (uint)options.EventCapacity,
            RawInput = options.RawInput ? 1u : 0,
            DisabledFallbacks = (options.CommunityMappings ? 0u : 1) | (options.AutomaticMappings ? 0u : 2),
        };
        IntPtr context;
        var status = create(&native, &context);
        if (status != 0)
            throw new FreeStickException((FreeStickStatus)status, $"FreeStick could not start: {StatusName(status)}");
        _context = context;
        _rawInput = options.RawInput;
    }

    /// <summary>The version of the FreeStick library, for example "1.1.0".</summary>
    public static string CoreVersion
    {
        get
        {
            CheckLibrary();
            return Text(Native.freestick_core_version());
        }
    }

    /// <summary>The C API version of the FreeStick library.</summary>
    public static Version ApiVersion
    {
        get
        {
            CheckLibrary();
            return ToVersion(Native.freestick_api_version());
        }
    }

    /// <summary>The clock of <see cref="ControllerEvent.ObservedNanoseconds"/>.</summary>
    public static long NowNanoseconds
    {
        get
        {
            CheckLibrary();
            return Native.freestick_now_ns();
        }
    }

    /// <summary>Reads new input from backends that poll and queues events.</summary>
    public void Update() => Check(Native.freestick_update(Live));

    /// <summary>Updates until events are waiting or <paramref name="timeout"/> has passed.</summary>
    /// <remarks>For programs without an event loop of their own: on macOS controller input arrives through the main
    /// run loop, which this runs meanwhile. Programs with a window or a game loop call <see cref="Update"/>
    /// instead.</remarks>
    /// <param name="timeout"><see cref="Timeout.InfiniteTimeSpan"/> for no limit.</param>
    /// <param name="cancellationToken">Ends the wait early, within a tenth of a second.</param>
    /// <returns>Whether events are waiting.</returns>
    /// <exception cref="OperationCanceledException">The token was cancelled.</exception>
    public bool Wait(TimeSpan timeout, CancellationToken cancellationToken = default)
    {
        const double slice = 100;
        var forever = timeout == Timeout.InfiniteTimeSpan;
        if (!forever) ArgumentOutOfRangeException.ThrowIfLessThan(timeout, TimeSpan.Zero);
        var start = Stopwatch.GetTimestamp();
        while (true)
        {
            cancellationToken.ThrowIfCancellationRequested();
            var left = forever ? slice : (timeout - Stopwatch.GetElapsedTime(start)).TotalMilliseconds;
            uint count;
            Check(Native.freestick_wait(Live, (uint)Math.Ceiling(Math.Clamp(left, 0, slice)), &count));
            if (count > 0) return true;
            if (!forever && Stopwatch.GetElapsedTime(start) >= timeout) return false;
        }
    }

    /// <summary>Moves queued events, oldest first, into <paramref name="events"/>. Allocates nothing.</summary>
    /// <returns>How many events were read; fewer than the length of <paramref name="events"/> when no more are
    /// waiting.</returns>
    public int ReadEvents(Span<ControllerEvent> events)
    {
        var context = Live;
        if (events.IsEmpty) return 0;
        uint count;
        fixed (ControllerEvent* buffer = events)
            Check(Native.freestick_read_events(context, buffer, (uint)events.Length, (uint)sizeof(ControllerEvent), &count));
        return (int)count;
    }

    /// <summary>Removes and returns up to <paramref name="maximum"/> queued events, oldest first.</summary>
    public ControllerEvent[] ReadEvents(int maximum = 256)
    {
        ArgumentOutOfRangeException.ThrowIfNegative(maximum);
        var events = new ControllerEvent[maximum];
        var count = ReadEvents(events.AsSpan());
        return events[..count];
    }

    /// <summary>Whether <see cref="ControllerEventKind.RawInput"/> events are queued. Off costs nothing.</summary>
    public bool RawInput
    {
        get => _rawInput;
        set
        {
            Check(Native.freestick_set_raw_input(Live, value ? 1u : 0));
            _rawInput = value;
        }
    }

    /// <summary>The IDs of the connected controllers, ascending.</summary>
    public IReadOnlyList<uint> DeviceIds =>
        Read<uint>(8, (buffer, capacity, count) => Native.freestick_get_device_ids(Live, buffer, capacity, count)) ?? [];

    /// <summary>What FreeStick knows about a controller; null when it is not connected.</summary>
    public ControllerInfo? GetController(uint deviceId)
    {
        var info = new Native.DeviceInfo { StructSize = (uint)sizeof(Native.DeviceInfo) };
        var status = Native.freestick_get_device_info(Live, deviceId, &info);
        if (status == (int)FreeStickStatus.NotFound) return null;
        Check(status);
        return new ControllerInfo
        {
            Id = info.DeviceId,
            Connection = info.Connection,
            Name = DeviceName(deviceId, 0),
            VendorName = DeviceName(deviceId, 1),
            ProductName = DeviceName(deviceId, 2),
            Api = (ControllerApi)info.Api,
            VendorId = info.VendorId,
            ProductId = info.ProductId,
            VendorIdSource = (InfoSource)info.VendorIdSource,
            ProductIdSource = (InfoSource)info.ProductIdSource,
            VendorNameSource = (InfoSource)info.VendorNameSource,
            ProductNameSource = (InfoSource)info.ProductNameSource,
            ElementCount = (int)info.ElementCount,
            ButtonCount = (int)info.ButtonCount,
            AxisCount = (int)info.AxisCount,
            HatCount = (int)info.HatCount,
            TriggerCount = (int)info.TriggerCount,
            UnknownElementCount = (int)info.UnknownCount,
            ElementsSource = (InfoSource)info.ElementsSource,
            Inputs = Read<ControllerInput>(64, (buffer, capacity, count) =>
                Native.freestick_get_device_inputs(Live, deviceId, buffer, capacity, count)) ?? [],
            MappingSource = (MappingSource)info.MappingSource,
            RawValueSource = (InfoSource)info.RawValueSource,
            ForceFeedback = info.ForceFeedback != 0,
            Vibration = (VibrationSupport)info.Vibration,
        };
    }

    /// <summary>The controller's elements, by ID; empty when it is not connected.</summary>
    public IReadOnlyList<ElementInfo> GetElements(uint deviceId)
    {
        var elements = Read<Native.Element>(32, (buffer, capacity, count) =>
            Native.freestick_get_elements(Live, deviceId, buffer, capacity, (uint)sizeof(Native.Element), count)) ?? [];
        return Array.ConvertAll(elements, element => new ElementInfo
        {
            Id = element.ElementId,
            Label = element.UsageSource == 0 ? "" : ElementLabel(element.UsagePage, element.Usage),
            Kind = (ElementKind)element.Kind,
            KindSource = (InfoSource)element.KindSource,
            Minimum = element.Minimum,
            Maximum = element.Maximum,
            RangeSource = (InfoSource)element.RangeSource,
            UsagePage = element.UsagePage,
            Usage = element.Usage,
            UsageSource = (InfoSource)element.UsageSource,
            MappingSource = (MappingSource)element.MappingSource,
            HasReportedValue = element.HasReportedValue != 0,
            Inputs = MemoryMarshal.Cast<int, ControllerInput>(new ReadOnlySpan<int>(element.Inputs,
                (int)Math.Min(element.InputCount, Native.ElementMaxInputs))).ToArray(),
        });
    }

    /// <summary>The current state of each named input of a controller, in input order; empty when it is not
    /// connected.</summary>
    /// <remarks>The inputs <see cref="ControllerInfo.Inputs"/> lists and any other mapped input that has reported;
    /// elements without a mapping are not included. The states include events not read yet and events lost to an
    /// overflow, so after <see cref="ControllerEventKind.EventsLost"/> read them again and skip queued events whose
    /// sequence is not later than <see cref="InputState.Sequence"/>.</remarks>
    public IReadOnlyList<InputState> GetInputStates(uint deviceId) =>
        Read<InputState>(64, (buffer, capacity, count) =>
            Native.freestick_get_input_states(Live, deviceId, buffer, capacity, (uint)sizeof(InputState), count)) ?? [];

    /// <summary>Maps a two-state element (a button) of every controller with this vendor and product ID, replacing
    /// the element's mapping.</summary>
    /// <remarks>Mappings apply to backends that use FreeStick's mapping tables (IOHID, DirectInput).</remarks>
    public void AddButtonMapping(uint vendorId, uint productId, uint elementId, ControllerInput input) =>
        Check(Native.freestick_add_button_mapping(Live, vendorId, productId, elementId, (int)input));

    /// <summary>Maps the values <paramref name="minimum"/> to <paramref name="maximum"/> of an element: an axis or
    /// trigger (<see cref="InputAction.Changed"/>), or a hat position (<see cref="InputAction.Pressed"/>).</summary>
    public void AddRangeMapping(uint vendorId, uint productId, uint elementId, int minimum, int maximum,
        ControllerInput input, InputAction action = InputAction.Changed) =>
        Check(Native.freestick_add_range_mapping(Live, vendorId, productId, elementId, minimum, maximum, (int)input, (uint)action));

    /// <summary>Removes every mapping of a vendor and product ID, built-in ones included.</summary>
    public void RemoveMappings(uint vendorId, uint productId) =>
        Check(Native.freestick_remove_mappings(Live, vendorId, productId));

    /// <summary>Where the mapping of a vendor and product ID comes from.</summary>
    public MappingSource GetMappingSource(uint vendorId, uint productId)
    {
        uint source;
        Check(Native.freestick_get_mapping_source(Live, vendorId, productId, &source));
        return (MappingSource)source;
    }

    /// <summary>Uses another copy of the community list in place of the bundled one.</summary>
    /// <remarks>FreeStick does not download anything itself and does not keep the list for the next run. Connected
    /// controllers follow straight away.</remarks>
    /// <param name="text">The contents of gamecontrollerdb.txt from https://github.com/mdqinc/SDL_GameControllerDB,
    /// for example a newer one the program downloaded.</param>
    /// <returns>How many controllers the list has.</returns>
    /// <exception cref="FreeStickException"><see cref="FreeStickStatus.InvalidArgument"/>: there is nothing in it
    /// FreeStick can use. The current list is kept.</exception>
    public int LoadCommunityMappings(string text)
    {
        ArgumentNullException.ThrowIfNull(text);
        var bytes = Encoding.UTF8.GetBytes(text);
        uint count;
        fixed (byte* buffer = bytes)
            Check(Native.freestick_load_community_mappings(Live, buffer, (uint)bytes.Length, &count));
        return (int)count;
    }

    /// <summary>Plays the controller's default rumble.</summary>
    public void Rumble(uint deviceId) => Check(Native.freestick_rumble(Live, deviceId));

    /// <summary>Rumbles the weak (high-frequency) and strong (low-frequency) motors, 0 to 1 (see
    /// <see cref="ControllerInfo.Vibration"/>).</summary>
    /// <exception cref="FreeStickException"><see cref="FreeStickStatus.Unsupported"/>: the controller cannot.</exception>
    public void Vibrate(uint deviceId, float weak, float strong, TimeSpan duration)
    {
        var milliseconds = Math.Round(duration.TotalMilliseconds);
        if (milliseconds is < 0 or > uint.MaxValue) throw new ArgumentOutOfRangeException(nameof(duration));
        Check(Native.freestick_vibrate(Live, deviceId, weak, strong, (uint)milliseconds));
    }

    /// <summary>Stops a rumble, where <see cref="VibrationSupport.Stop"/>.</summary>
    public void StopVibration(uint deviceId) => Check(Native.freestick_stop_vibration(Live, deviceId));

    /// <summary>Stops FreeStick. Like every call, it must come from the thread that created the context.</summary>
    public void Dispose()
    {
        if (_context == IntPtr.Zero) return;
        if (Environment.CurrentManagedThreadId != _thread)
            throw new FreeStickException(FreeStickStatus.WrongThread, "dispose the context on the thread that created it");
        Native.freestick_destroy(_context);
        _context = IntPtr.Zero;
    }

    private IntPtr Live
    {
        get
        {
            ObjectDisposedException.ThrowIf(_context == IntPtr.Zero, this);
            return _context;
        }
    }

    private static void CheckLibrary()
    {
        uint version;
        try
        {
            version = Native.freestick_api_version();
        }
        catch (Exception error) when (error is DllNotFoundException or EntryPointNotFoundException or BadImageFormatException)
        {
            throw new FreeStickException(FreeStickStatus.Unavailable, $"The FreeStick library could not be loaded: {error.Message}", error);
        }
        if (version >> 16 != Native.ApiVersion >> 16)
            throw new FreeStickException(FreeStickStatus.VersionMismatch,
                $"The FreeStick library has C API {ToVersion(version)}; this package needs {ToVersion(Native.ApiVersion)}");
    }

    private static Version ToVersion(uint version) =>
        new((int)(version >> 16), (int)(version >> 8 & 0xff), (int)(version & 0xff));

    private static string Text(byte* text) => Marshal.PtrToStringUTF8((IntPtr)text) ?? "";

    private static string StatusName(int status) => Text(Native.freestick_status_name(status));

    private void Check(int status)
    {
        if (status == 0) return;
        var message = Text(Native.freestick_last_error(_context));
        throw new FreeStickException((FreeStickStatus)status, message.Length > 0 ? message : StatusName(status));
    }

    private delegate int Fill<T>(T* buffer, uint capacity, uint* count) where T : unmanaged;

    // Reads an array, growing the buffer while the C API says it is too small.
    // Null when the controller is not connected.
    private T[]? Read<T>(int capacity, Fill<T> fill) where T : unmanaged
    {
        while (true)
        {
            var items = new T[capacity];
            uint count;
            int status;
            fixed (T* buffer = items)
                status = fill(buffer, (uint)capacity, &count);
            if (status == (int)FreeStickStatus.NotFound) return null;
            if (status != (int)FreeStickStatus.BufferTooSmall)
            {
                Check(status);
                return items[..(int)count];
            }
            capacity = (int)count;
        }
    }

    private string Text(Fill<byte> fill)
    {
        var bytes = new byte[256];
        while (true)
        {
            uint length;
            int status;
            fixed (byte* buffer = bytes)
                status = fill(buffer, (uint)bytes.Length, &length);
            if (status != (int)FreeStickStatus.BufferTooSmall)
            {
                Check(status);
                return Encoding.UTF8.GetString(bytes, 0, (int)length);
            }
            bytes = new byte[length + 1];
        }
    }

    private string DeviceName(uint deviceId, uint which) =>
        Text((buffer, capacity, length) => Native.freestick_get_device_name(Live, deviceId, which, buffer, capacity, length));

    private string ElementLabel(uint usagePage, uint usage) =>
        Text((buffer, capacity, length) => Native.freestick_element_label(usagePage, usage, buffer, capacity, length));
}
