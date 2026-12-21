// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).

using System.Runtime.InteropServices;

namespace FreeStick;

/// <summary>A FreeStick call failed; <see cref="Status"/> says why.</summary>
public sealed class FreeStickException : Exception
{
    internal FreeStickException(FreeStickStatus status, string message, Exception? inner = null) : base(message, inner) =>
        Status = status;

    /// <summary>Why the call failed.</summary>
    public FreeStickStatus Status { get; }
}

/// <summary>How to create a <see cref="FreeStickContext"/>.</summary>
public sealed class FreeStickOptions
{
    /// <summary>Events kept between reads (1024). When more arrive, the rest are counted and reported by one
    /// <see cref="ControllerEventKind.EventsLost"/> event.</summary>
    public int EventCapacity { get; init; } = 1024;

    /// <summary>Queue <see cref="ControllerEventKind.RawInput"/> events from the start.</summary>
    public bool RawInput { get; init; }

    /// <summary>Use the community list for controllers that neither FreeStick nor the platform knows
    /// (<see cref="FreeStickContext.LoadCommunityMappings"/>).</summary>
    public bool CommunityMappings { get; init; } = true;

    /// <summary>For controllers on no list, map the controls their own description makes clear.</summary>
    public bool AutomaticMappings { get; init; } = true;
}

/// <summary>When the platform received an input, where the backend knows it.</summary>
/// <param name="Nanoseconds">On <paramref name="Clock"/>; not wall-clock time.</param>
/// <param name="Clock">The clock the time is on.</param>
/// <param name="Polled">FreeStick polled the value; otherwise the operating system reported the time.</param>
/// <param name="ResolutionNanoseconds">The smallest step of the clock; 0 when not known.</param>
public readonly record struct SourceTime(long Nanoseconds, SourceClock Clock, bool Polled, long ResolutionNanoseconds);

/// <summary>Something FreeStick reported. Events arrive in order. Which properties apply depends on
/// <see cref="Kind"/>; the others are 0.</summary>
[StructLayout(LayoutKind.Sequential)]
public readonly struct ControllerEvent
{
    // The C API's freestick_event: events are read straight into this struct.
    private readonly ulong _sequence;
    private readonly long _observedNanoseconds;
    private readonly long _sourceNanoseconds;
    private readonly uint _type;
    private readonly uint _deviceId;
    private readonly uint _elementId;
    private readonly int _input;
    private readonly uint _action;
    private readonly float _value;
    private readonly float _previousValue;
    private readonly int _rawValue;
    private readonly int _rawMinimum;
    private readonly int _rawMaximum;
    private readonly uint _rawValueSource;
    private readonly uint _sourceTime;
    private readonly uint _sourceClock;
    private readonly uint _sourceResolution;
    private readonly uint _lostCount;
    private readonly uint _connection;

    /// <summary>What the event reports.</summary>
    public ControllerEventKind Kind => _type switch
    {
        1 => ControllerEventKind.Connected,
        2 => ControllerEventKind.Disconnected,
        3 or 4 or 5 or 6 => ControllerEventKind.InputChanged,
        7 => ControllerEventKind.RawInput,
        8 => ControllerEventKind.EventsLost,
        _ => ControllerEventKind.Unknown,
    };

    /// <summary>1 for the first event, one more for each event after it, lost events included.</summary>
    public ulong Sequence => _sequence;

    /// <summary>The controller, as in <see cref="FreeStickContext.DeviceIds"/>.</summary>
    public uint DeviceId => _deviceId;

    /// <summary>The controller's connection number (<see cref="ControllerInfo.Connection"/>). A device ID can be
    /// reused after a controller disconnects, a connection number is not.</summary>
    public uint Connection => _connection;

    /// <summary>When FreeStick queued the event, on the clock of <see cref="FreeStickContext.NowNanoseconds"/>.</summary>
    public long ObservedNanoseconds => _observedNanoseconds;

    /// <summary>InputChanged: the named input.</summary>
    public ControllerInput Input => (ControllerInput)_input;

    /// <summary>InputChanged: pressed, released or moved.</summary>
    public InputAction Action => (InputAction)_action;

    /// <summary>InputChanged: the input was pressed.</summary>
    public bool IsPress => Kind == ControllerEventKind.InputChanged && Action == InputAction.Pressed;

    /// <summary>InputChanged: the input was released.</summary>
    public bool IsRelease => Kind == ControllerEventKind.InputChanged && Action == InputAction.Released;

    /// <summary>InputChanged: the input's value. Sticks are -1 (left, up) to 1. Triggers are 0 at rest to 1 fully
    /// pressed. Buttons are 0 when released and 1 when pressed; on Apple devices, a pressure-sensitive button
    /// reports how hard it is pressed, between 0 and 1.</summary>
    public float Value => _value;

    /// <summary>InputChanged: the value before this event.</summary>
    public float PreviousValue => _previousValue;

    /// <summary>InputChanged and RawInput: the element that changed.</summary>
    public uint ElementId => _elementId;

    /// <summary>InputChanged: false for an element without a mapping (<see cref="Input"/> is then one of the
    /// unknown inputs).</summary>
    public bool IsMapped => _type is 3 or 4 or 5;

    /// <summary>RawInput: the element's value before mapping.</summary>
    public int RawValue => _rawValue;

    /// <summary>RawInput: the smallest value of the element.</summary>
    public int RawMinimum => _rawMinimum;

    /// <summary>RawInput: the largest value of the element.</summary>
    public int RawMaximum => _rawMaximum;

    /// <summary>RawInput: whether the value is from the controller's report (<see cref="InfoSource.Device"/>) or one
    /// the platform processed (<see cref="InfoSource.Platform"/>).</summary>
    public InfoSource RawValueSource => (InfoSource)_rawValueSource;

    /// <summary>InputChanged and RawInput: when the platform received the input; null when not known.</summary>
    public SourceTime? SourceTime => _sourceTime == 0
        ? null
        : new SourceTime(_sourceNanoseconds, (SourceClock)_sourceClock, _sourceTime == 2, _sourceResolution);

    /// <summary>EventsLost: how many events were lost.</summary>
    public uint LostCount => _lostCount;

    /// <inheritdoc/>
    public override string ToString() => Kind switch
    {
        ControllerEventKind.InputChanged => $"{Kind} {DeviceId}: {Input} {Action} {Value}",
        ControllerEventKind.RawInput => $"{Kind} {DeviceId}: element 0x{ElementId:x} {RawValue}",
        ControllerEventKind.EventsLost => $"{Kind}: {LostCount}",
        _ => $"{Kind} {DeviceId}",
    };
}

/// <summary>What FreeStick knows about a connected controller. Each value comes with its source.</summary>
public sealed record ControllerInfo
{
    internal ControllerInfo() { }

    /// <summary>The controller's ID while it is connected.</summary>
    public uint Id { get; internal init; }
    /// <summary>New for each connection and never reused by a context, unlike <see cref="Id"/>.</summary>
    public uint Connection { get; internal init; }
    /// <summary>The name FreeStick shows for the controller; empty when unknown.</summary>
    public string Name { get; internal init; } = "";
    /// <summary>The vendor's name; empty when unknown.</summary>
    public string VendorName { get; internal init; } = "";
    /// <summary>The product's name; empty when unknown.</summary>
    public string ProductName { get; internal init; } = "";
    /// <summary>The API the controller is read through.</summary>
    public ControllerApi Api { get; internal init; }
    /// <summary>The USB vendor ID.</summary>
    public uint VendorId { get; internal init; }
    /// <summary>The USB product ID.</summary>
    public uint ProductId { get; internal init; }
    /// <summary>Where <see cref="VendorId"/> comes from.</summary>
    public InfoSource VendorIdSource { get; internal init; }
    /// <summary>Where <see cref="ProductId"/> comes from.</summary>
    public InfoSource ProductIdSource { get; internal init; }
    /// <summary>Where <see cref="VendorName"/> comes from.</summary>
    public InfoSource VendorNameSource { get; internal init; }
    /// <summary>Where <see cref="ProductName"/> comes from.</summary>
    public InfoSource ProductNameSource { get; internal init; }
    /// <summary>How many elements the controller has.</summary>
    public int ElementCount { get; internal init; }
    /// <summary>How many elements are buttons.</summary>
    public int ButtonCount { get; internal init; }
    /// <summary>How many elements are axes.</summary>
    public int AxisCount { get; internal init; }
    /// <summary>How many elements are hat switches.</summary>
    public int HatCount { get; internal init; }
    /// <summary>How many elements are triggers.</summary>
    public int TriggerCount { get; internal init; }
    /// <summary>How many elements are of a kind that is not reported.</summary>
    public int UnknownElementCount { get; internal init; }
    /// <summary>Where the elements come from.</summary>
    public InfoSource ElementsSource { get; internal init; }
    /// <summary>The named inputs the controller has.</summary>
    public IReadOnlyList<ControllerInput> Inputs { get; internal init; } = [];
    /// <summary>Where the mapping comes from; treat <see cref="MappingSource.Community"/> and
    /// <see cref="MappingSource.Automatic"/> as unverified.</summary>
    public MappingSource MappingSource { get; internal init; }
    /// <summary>Where raw values come from; Unknown when the backend reports none.</summary>
    public InfoSource RawValueSource { get; internal init; }
    /// <summary>The platform reports that it can rumble the controller.</summary>
    public bool ForceFeedback { get; internal init; }
    /// <summary>What rumble the controller supports.</summary>
    public VibrationSupport Vibration { get; internal init; }

    /// <summary>Whether the vendor and product IDs are real, not stand-ins or unknown.</summary>
    public bool HasRealIds => VendorIdSource is InfoSource.Device or InfoSource.Platform &&
                              ProductIdSource is InfoSource.Device or InfoSource.Platform;
}

/// <summary>One element (button, axis, hat or trigger) of a controller.</summary>
public sealed record ElementInfo
{
    internal ElementInfo() { }

    /// <summary>The element's ID, as in <see cref="ControllerEvent.ElementId"/>.</summary>
    public uint Id { get; internal init; }
    /// <summary>The English name of the physical control, from its HID usage: "Button 3", "X axis", "Hat switch".
    /// The number is the one the controller gives the button, not where the button is. For elements without
    /// <see cref="Inputs"/>; empty when there is no common name.</summary>
    public string Label { get; internal init; } = "";
    /// <summary>The kind of element.</summary>
    public ElementKind Kind { get; internal init; }
    /// <summary>Where <see cref="Kind"/> comes from.</summary>
    public InfoSource KindSource { get; internal init; }
    /// <summary>The smallest raw value.</summary>
    public int Minimum { get; internal init; }
    /// <summary>The largest raw value.</summary>
    public int Maximum { get; internal init; }
    /// <summary>Where the range comes from.</summary>
    public InfoSource RangeSource { get; internal init; }
    /// <summary>The HID usage page, when <see cref="UsageSource"/> is not Unknown.</summary>
    public uint UsagePage { get; internal init; }
    /// <summary>The HID usage, when <see cref="UsageSource"/> is not Unknown.</summary>
    public uint Usage { get; internal init; }
    /// <summary>Where the usage comes from.</summary>
    public InfoSource UsageSource { get; internal init; }
    /// <summary>Where the element's mapping comes from.</summary>
    public MappingSource MappingSource { get; internal init; }
    /// <summary>Whether the element has reported a value.</summary>
    public bool HasReportedValue { get; internal init; }
    /// <summary>The named inputs the element is mapped to.</summary>
    public IReadOnlyList<ControllerInput> Inputs { get; internal init; } = [];
}

/// <summary>The current state of one named input, as its last event reported it.</summary>
[StructLayout(LayoutKind.Sequential)]
public readonly struct InputState
{
    // The C API's freestick_input_state.
    private readonly ulong _sequence;
    private readonly long _observedNanoseconds;
    private readonly int _input;
    private readonly uint _action;
    private readonly float _value;
    private readonly uint _elementId;

    /// <summary>The input.</summary>
    public ControllerInput Input => (ControllerInput)_input;
    /// <summary>The action of the last event; meaningful only when <see cref="Reported"/>.</summary>
    public InputAction Action => (InputAction)_action;
    /// <summary>The value of the last event (see <see cref="ControllerEvent.Value"/>).</summary>
    public float Value => _value;
    /// <summary>The element that last changed it.</summary>
    public uint ElementId => _elementId;
    /// <summary>The sequence of the event that last changed it; 0 when the input has not reported since the
    /// context saw the controller connect. A queued event with this sequence or an earlier one is already part of
    /// the state.</summary>
    public ulong Sequence => _sequence;
    /// <summary>When FreeStick queued that event.</summary>
    public long ObservedNanoseconds => _observedNanoseconds;
    /// <summary>Whether the input has reported.</summary>
    public bool Reported => _sequence != 0;
    /// <summary>Whether the input is pressed.</summary>
    public bool IsPressed => Reported && Action == InputAction.Pressed;
}
