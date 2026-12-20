// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
//
// Shows controllers as they connect and what they send. Ctrl+C ends it.
//
//   dotnet run             named inputs
//   dotnet run -- --raw    also raw element values
//   dotnet run -- --check  starts and stops FreeStick, without waiting

using FreeStick;

using var stop = new CancellationTokenSource();
Console.CancelKeyPress += (_, e) =>
{
    e.Cancel = true;
    stop.Cancel();
};

using var freestick = new FreeStickContext(new FreeStickOptions { RawInput = args.Contains("--raw") });
Console.WriteLine($"FreeStick {FreeStickContext.CoreVersion}, C API {FreeStickContext.ApiVersion}");
if (args.Contains("--check"))
{
    freestick.Wait(TimeSpan.FromMilliseconds(200));
    Console.WriteLine($"{freestick.DeviceIds.Count} controllers");
    return;
}

Console.WriteLine("Connect a controller and press its buttons. Ctrl+C ends.");
var events = new ControllerEvent[64];
try
{
    while (true)
    {
        freestick.Wait(Timeout.InfiniteTimeSpan, stop.Token);
        var count = freestick.ReadEvents(events);
        foreach (var e in events.AsSpan(0, count))
            Show(e);
    }
}
catch (OperationCanceledException)
{
}

void Show(in ControllerEvent e)
{
    switch (e.Kind)
    {
        case ControllerEventKind.Connected when freestick.GetController(e.DeviceId) is { } info:
            var unverified = info.MappingSource is MappingSource.Community or MappingSource.Automatic;
            Console.WriteLine($"[{info.Id}] {(info.Name.Length > 0 ? info.Name : "Controller")}: {info.ButtonCount} buttons, " +
                              $"{info.AxisCount} axes, {info.Inputs.Count} named inputs, through {info.Api}" +
                              (unverified ? " (unverified mapping)" : ""));
            break;
        case ControllerEventKind.Disconnected:
            Console.WriteLine($"[{e.DeviceId}] disconnected");
            break;
        case ControllerEventKind.InputChanged when e.IsMapped:
            Console.WriteLine($"[{e.DeviceId}] {e.Input} {e.Action} {e.Value:0.000}");
            break;
        case ControllerEventKind.InputChanged:
            Console.WriteLine($"[{e.DeviceId}] element 0x{e.ElementId:x} {e.Value:0.000} (no mapping)");
            break;
        case ControllerEventKind.RawInput:
            Console.WriteLine($"[{e.DeviceId}] raw 0x{e.ElementId:x} = {e.RawValue} ({e.RawMinimum}..{e.RawMaximum})");
            break;
        case ControllerEventKind.EventsLost:
            Console.WriteLine($"{e.LostCount} events lost");
            break;
    }
}
