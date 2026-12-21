// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).

using System.Runtime.InteropServices;
using Xunit;

namespace FreeStick.Tests;

/// <summary>The C API's test library, which drives test controllers in place of real ones (bindings/c, target
/// FreeStickCTestHooks). FREESTICK_C_LIBRARY names it; the tests that need it are skipped without it.</summary>
internal static unsafe class Hooks
{
    private static readonly IntPtr Library = Load();
    public static bool Available => Library != IntPtr.Zero;

    private static IntPtr Load()
    {
        var path = Environment.GetEnvironmentVariable("FREESTICK_C_LIBRARY");
        return !string.IsNullOrEmpty(path) && NativeLibrary.TryLoad(path, out var library) &&
               NativeLibrary.TryGetExport(library, "freestick_test_create", out _) ? library : IntPtr.Zero;
    }

    private static IntPtr Function(string name) => NativeLibrary.GetExport(Library, name);

    public static FreeStickContext Open(FreeStickOptions? options = null) =>
        new(options, (native, context) =>
            ((delegate* unmanaged[Cdecl]<Native.Options*, IntPtr*, int>)Function("freestick_test_create"))(native, context));
    public static uint Connect(uint vendor, uint product) =>
        ((delegate* unmanaged[Cdecl]<uint, uint, uint>)Function("freestick_test_connect"))(vendor, product);
    public static void Send(uint device, uint element, int value) =>
        Assert.Equal(1, ((delegate* unmanaged[Cdecl]<uint, uint, int, int>)Function("freestick_test_send"))(device, element, value));
    public static void Disconnect(uint device) =>
        ((delegate* unmanaged[Cdecl]<uint, void>)Function("freestick_test_disconnect"))(device);
}

// One class: the test library's controllers are shared, and the tests of a
// class run one after another.
public sealed class ContextTests : IDisposable
{
    private const uint Logitech = 0x046d, F310 = 0xc21d; // F310 in XInput mode, which FreeStick maps
    private const uint UnknownVendor = 0xf5f5, UnknownProduct = 0x0101;
    private const uint Button1 = 0x00090001, Button12 = 0x0009000c, ZAxis = 0x00010032, XAxis = 0x00010030;

    private readonly List<uint> _connected = [];
    private readonly List<FreeStickContext> _open = [];

    private FreeStickContext Open(FreeStickOptions? options = null)
    {
        Skip.IfNot(Hooks.Available, "FREESTICK_C_LIBRARY does not name the C API's test library");
        var context = Hooks.Open(options);
        _open.Add(context);
        return context;
    }

    private uint Plug(uint vendor = Logitech, uint product = F310)
    {
        var id = Hooks.Connect(vendor, product);
        _connected.Add(id);
        return id;
    }

    public void Dispose()
    {
        _connected.ForEach(Hooks.Disconnect);
        _open.ForEach(context => context.Dispose());
    }

    [Fact]
    public unsafe void StructSizesMatchTheCApi()
    {
        // The same sizes as the static assertions in bindings/c/tests.
        Assert.Equal(20, sizeof(Native.Options));
        Assert.Equal(88, sizeof(ControllerEvent));
        Assert.Equal(88, sizeof(Native.DeviceInfo));
        Assert.Equal(80, sizeof(Native.Element));
        Assert.Equal(32, sizeof(InputState));
    }

    [SkippableFact]
    public void ConnectionAndInput()
    {
        var freestick = Open();
        var id = Plug();
        freestick.Update();
        Assert.Equal([id], freestick.DeviceIds);
        var connected = Assert.Single(freestick.ReadEvents());
        Assert.Equal((ControllerEventKind.Connected, id), (connected.Kind, connected.DeviceId));
        Assert.Equal(freestick.GetController(id)!.Connection, connected.Connection);

        Hooks.Send(id, Button1, 1);
        Hooks.Send(id, Button1, 0);
        var events = freestick.ReadEvents();
        Assert.Equal(2, events.Length);
        Assert.Equal(ControllerEventKind.InputChanged, events[0].Kind);
        Assert.True(events[0].IsPress && events[0].IsMapped && !events[0].IsRelease);
        Assert.Equal((1f, Button1, 2ul), (events[0].Value, events[0].ElementId, events[0].Sequence));
        Assert.True(events[1].IsRelease);
        Assert.Equal((0f, 1f), (events[1].Value, events[1].PreviousValue));

        Hooks.Disconnect(id);
        _connected.Clear();
        Assert.Equal(ControllerEventKind.Disconnected, Assert.Single(freestick.ReadEvents()).Kind);
        Assert.Empty(freestick.DeviceIds);
        Assert.False(connected.IsPress || connected.IsRelease || connected.IsMapped);
    }

    [SkippableFact]
    public void ReadsInPartsWithoutAllocating()
    {
        var freestick = Open();
        var id = Plug();
        foreach (var value in new[] { 1, 0, 1, 0 }) Hooks.Send(id, Button1, value);
        Assert.Empty(freestick.ReadEvents(0));
        var buffer = new ControllerEvent[2];
        Assert.Equal(2, freestick.ReadEvents(buffer));
        Assert.Equal([1ul, 2ul], buffer.Select(e => e.Sequence));
        var before = GC.GetAllocatedBytesForCurrentThread();
        var count = freestick.ReadEvents(buffer);
        freestick.Update();
        var allocated = GC.GetAllocatedBytesForCurrentThread() - before;
        Assert.Equal((2, 0L), (count, allocated));
        Assert.Equal(1, freestick.ReadEvents(buffer));
        Assert.Equal(0, freestick.ReadEvents(buffer));
    }

    [SkippableFact]
    public void Waits()
    {
        var freestick = Open();
        var start = System.Diagnostics.Stopwatch.StartNew();
        Assert.False(freestick.Wait(TimeSpan.FromMilliseconds(150)));
        Assert.True(start.ElapsedMilliseconds >= 150);
        Assert.False(freestick.Wait(TimeSpan.Zero));
        Assert.Throws<ArgumentOutOfRangeException>(() => freestick.Wait(TimeSpan.FromSeconds(-2)));
        using var cancel = new CancellationTokenSource(50);
        Assert.Throws<OperationCanceledException>(() => freestick.Wait(Timeout.InfiniteTimeSpan, cancel.Token));
        Plug();
        Assert.True(freestick.Wait(Timeout.InfiniteTimeSpan));
        Assert.Single(freestick.ReadEvents());
    }

    [SkippableFact]
    public void EventsLostAndStates()
    {
        var freestick = Open(new FreeStickOptions { EventCapacity = 2 });
        var id = Plug();
        foreach (var value in new[] { 1, 0, 1 }) Hooks.Send(id, Button1, value);
        var events = freestick.ReadEvents();
        Assert.Equal((ControllerEventKind.EventsLost, 2u, 0u), (events[^1].Kind, events[^1].LostCount, events[^1].DeviceId));
        var states = freestick.GetInputStates(id);
        Assert.Equal(states.OrderBy(s => s.Input).Select(s => s.Input), states.Select(s => s.Input));
        var state = states.Single(s => s.Input == events[1].Input);
        Assert.True(state.Reported && state.IsPressed);
        Assert.Equal((4ul, Button1), (state.Sequence, state.ElementId));
        Assert.DoesNotContain(states, s => !s.Reported && s.IsPressed);
    }

    [SkippableFact]
    public void RawInput()
    {
        var freestick = Open();
        var id = Plug();
        Assert.False(freestick.RawInput);
        freestick.RawInput = true;
        Assert.True(freestick.RawInput);
        Hooks.Send(id, ZAxis, 255);
        var raw = Assert.Single(freestick.ReadEvents(), e => e.Kind == ControllerEventKind.RawInput);
        Assert.Equal((ZAxis, 255, 0, 255), (raw.ElementId, raw.RawValue, raw.RawMinimum, raw.RawMaximum));
        freestick.RawInput = false;
        Hooks.Send(id, ZAxis, 0);
        Assert.DoesNotContain(freestick.ReadEvents(), e => e.Kind == ControllerEventKind.RawInput);
    }

    [SkippableFact]
    public void ControllerAndElements()
    {
        var freestick = Open();
        var id = Plug();
        var info = freestick.GetController(id)!;
        Assert.Equal((id, Logitech, F310), (info.Id, info.VendorId, info.ProductId));
        Assert.True(info.HasRealIds);
        Assert.Equal((4, MappingSource.BuiltIn), (info.ElementCount, info.MappingSource));
        Assert.NotEmpty(info.Inputs);
        var elements = freestick.GetElements(id).ToDictionary(e => e.Id);
        Assert.Equal(new[] { XAxis, ZAxis, Button1, Button12 }, elements.Keys.Order());
        Assert.Equal((-32768, 32767), (elements[XAxis].Minimum, elements[XAxis].Maximum));
        Assert.Equal(("Button 1", "X axis"), (elements[Button1].Label, elements[XAxis].Label));
    }

    [SkippableFact]
    public void NotConnected()
    {
        var freestick = Open();
        Assert.Null(freestick.GetController(12345));
        Assert.Empty(freestick.GetElements(12345));
        Assert.Empty(freestick.GetInputStates(12345));
        var error = Assert.Throws<FreeStickException>(() => freestick.Vibrate(12345, 0.5f, 0.5f, TimeSpan.FromSeconds(1)));
        Assert.Equal(FreeStickStatus.NotFound, error.Status);
        Assert.Throws<ArgumentOutOfRangeException>(() => freestick.Vibrate(12345, 1, 1, TimeSpan.FromSeconds(-1)));
    }

    [SkippableFact]
    public void Mappings()
    {
        var freestick = Open();
        var id = Plug(UnknownVendor, UnknownProduct);
        Assert.Equal(MappingSource.None, freestick.GetMappingSource(UnknownVendor, UnknownProduct));
        Hooks.Send(id, Button1, 1);
        Assert.False(freestick.ReadEvents()[^1].IsMapped);
        freestick.AddButtonMapping(UnknownVendor, UnknownProduct, Button12, ControllerInput.Start);
        freestick.AddRangeMapping(UnknownVendor, UnknownProduct, XAxis, -32768, 32767, ControllerInput.LeftX);
        Assert.Equal(MappingSource.Application, freestick.GetMappingSource(UnknownVendor, UnknownProduct));
        Hooks.Send(id, Button12, 1);
        var press = freestick.ReadEvents()[^1];
        Assert.Equal((ControllerInput.Start, InputAction.Pressed, true), (press.Input, press.Action, press.IsMapped));
        freestick.RemoveMappings(UnknownVendor, UnknownProduct);
        Assert.Equal(MappingSource.None, freestick.GetMappingSource(UnknownVendor, UnknownProduct));
    }

    [SkippableFact]
    public void CommunityMappings()
    {
        // A name outside ASCII: the length counts bytes.
        const string line = "03000000f5f500000101000000010000,Manette éàü,a:b1,b:b0,leftx:a0,lefttrigger:a1,platform:Mac OS X,\n";
        var freestick = Open();
        Plug(UnknownVendor, UnknownProduct);
        try
        {
            Assert.Equal(1, freestick.LoadCommunityMappings(line));
            Assert.Equal(MappingSource.Community, freestick.GetMappingSource(UnknownVendor, UnknownProduct));
            var error = Assert.Throws<FreeStickException>(() => freestick.LoadCommunityMappings("not a list"));
            Assert.Equal(FreeStickStatus.InvalidArgument, error.Status);
            Assert.Equal(MappingSource.Community, freestick.GetMappingSource(UnknownVendor, UnknownProduct));
            // Off in a new context.
            var without = Open(new FreeStickOptions { CommunityMappings = false });
            Assert.Equal(MappingSource.None, without.GetMappingSource(UnknownVendor, UnknownProduct));
        }
        finally
        {
            // Leave the library's shared test manager as it was found.
            Open().LoadCommunityMappings(line.Replace("f5f5", "f4f4"));
        }
    }

    [SkippableFact]
    public void OwnerThreadOnly()
    {
        var freestick = Open();
        var statuses = new List<FreeStickStatus>();
        var thread = new Thread(() =>
        {
            statuses.Add(Assert.Throws<FreeStickException>(freestick.Update).Status);
            statuses.Add(Assert.Throws<FreeStickException>(freestick.Dispose).Status);
        });
        thread.Start();
        thread.Join();
        Assert.Equal([FreeStickStatus.WrongThread, FreeStickStatus.WrongThread], statuses);
        freestick.Update();
    }

    [SkippableFact]
    public void Disposing()
    {
        var freestick = Open();
        freestick.Dispose();
        freestick.Dispose();
        Assert.Throws<ObjectDisposedException>(freestick.Update);
        Assert.Throws<ObjectDisposedException>(() => freestick.ReadEvents());
        Assert.Throws<ObjectDisposedException>(() => freestick.DeviceIds);
        Assert.Throws<ArgumentOutOfRangeException>(() => Open(new FreeStickOptions { EventCapacity = 0 }));
    }

    [SkippableFact]
    public void Versions()
    {
        Skip.IfNot(Hooks.Available, "FREESTICK_C_LIBRARY does not name the C API's test library");
        Assert.Matches(@"^\d+\.\d+\.\d+", FreeStickContext.CoreVersion);
        Assert.Equal(1, FreeStickContext.ApiVersion.Major);
        var before = FreeStickContext.NowNanoseconds;
        Assert.True(FreeStickContext.NowNanoseconds >= before);
    }
}
