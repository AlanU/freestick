// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).

namespace FreeStick;

// Every enumeration keeps the C API's numbering (bindings/c/include/freestick_c.h).
// A newer library can report values that are not listed here.

/// <summary>Why a FreeStick call failed (<see cref="FreeStickException.Status"/>).</summary>
public enum FreeStickStatus
{
    /// <summary>The call succeeded.</summary>
    Ok = 0,
    /// <summary>A value is out of range or not usable.</summary>
    InvalidArgument = 1,
    /// <summary>No such controller (it may have disconnected).</summary>
    NotFound = 2,
    /// <summary>A buffer was too small.</summary>
    BufferTooSmall = 3,
    /// <summary>The platform or controller cannot do it.</summary>
    Unsupported = 4,
    /// <summary>The library has another major version of the C API.</summary>
    VersionMismatch = 5,
    /// <summary>Called from another thread than the one that created the context.</summary>
    WrongThread = 6,
    /// <summary>Out of memory.</summary>
    OutOfMemory = 7,
    /// <summary>An error inside FreeStick.</summary>
    Internal = 8,
    /// <summary>The FreeStick library could not be loaded.</summary>
    Unavailable = 100,
}

/// <summary>Where a piece of information comes from.</summary>
public enum InfoSource
{
    /// <summary>Not reported.</summary>
    Unknown = 0,
    /// <summary>The controller itself, for example its HID descriptor.</summary>
    Device = 1,
    /// <summary>The platform API, which may process or rename it.</summary>
    Platform = 2,
    /// <summary>A FreeStick mapping.</summary>
    Mapping = 3,
    /// <summary>Seen at run time.</summary>
    Observed = 4,
    /// <summary>A stand-in value where the platform gives none.</summary>
    Substitute = 5,
}

/// <summary>The controller API a controller is read through.</summary>
public enum ControllerApi
{
    /// <summary>Not known.</summary>
    Unknown = 0,
    /// <summary>IOHID (macOS).</summary>
    IOHid = 1,
    /// <summary>Apple's GameController framework.</summary>
    GameController = 2,
    /// <summary>XInput (Windows).</summary>
    XInput = 3,
    /// <summary>DirectInput (Windows).</summary>
    DirectInput = 4,
    /// <summary>Android input devices.</summary>
    Android = 5,
    /// <summary>WebHID (browsers).</summary>
    WebHid = 6,
    /// <summary>The browser's Gamepad API.</summary>
    WebGamepad = 7,
    /// <summary>Linux hidraw.</summary>
    HidRaw = 8,
    /// <summary>Linux evdev (the kernel driver's events).</summary>
    Evdev = 9,
}

/// <summary>The kind of a controller element.</summary>
public enum ElementKind
{
    /// <summary>Not reported.</summary>
    Unknown = 0,
    /// <summary>A button.</summary>
    Button = 1,
    /// <summary>An axis.</summary>
    Axis = 2,
    /// <summary>A hat switch.</summary>
    Hat = 3,
    /// <summary>A trigger.</summary>
    Trigger = 4,
}

/// <summary>Where a controller's mapping comes from.</summary>
public enum MappingSource
{
    /// <summary>Unmapped: elements report unknown inputs.</summary>
    None = 0,
    /// <summary>Added by the application.</summary>
    Application = 1,
    /// <summary>FreeStick's built-in mapping.</summary>
    BuiltIn = 2,
    /// <summary>The platform's own mapping (GameController, XInput).</summary>
    Platform = 3,
    /// <summary>A C++ mapping provider registered with FreeStick.</summary>
    Provider = 4,
    /// <summary>The community list (SDL_GameControllerDB). Not checked by FreeStick.</summary>
    Community = 5,
    /// <summary>From the controller's own description: only the controls it makes clear.</summary>
    Automatic = 6,
}

/// <summary>Named controller inputs. Face buttons are named by position: <see cref="A"/> is the bottom
/// button on every controller.</summary>
public enum ControllerInput
{
    /// <summary>No input.</summary>
    None = 0,
    /// <summary>The bottom face button.</summary>
    A = 1,
    /// <summary>The right face button.</summary>
    B = 2,
    /// <summary>The left face button.</summary>
    X = 3,
    /// <summary>The top face button.</summary>
    Y = 4,
    /// <summary>The left shoulder button.</summary>
    LeftShoulder = 5,
    /// <summary>The right shoulder button.</summary>
    RightShoulder = 6,
    /// <summary>A digital left trigger.</summary>
    LeftShoulder2 = 7,
    /// <summary>A digital right trigger.</summary>
    RightShoulder2 = 8,
    /// <summary>Select, Back, View or Create.</summary>
    Select = 9,
    /// <summary>Start, Menu or Options.</summary>
    Start = 10,
    /// <summary>Pressing the left stick.</summary>
    LeftStickButton = 11,
    /// <summary>Pressing the right stick.</summary>
    RightStickButton = 12,
#pragma warning disable CS1591 // numbered buttons
    Button12 = 13,
    Button13 = 14,
    Button14 = 15,
    Button15 = 16,
    Button16 = 17,
#pragma warning restore CS1591
    /// <summary>The Xbox or PS button.</summary>
    Center = 18,
#pragma warning disable CS1591 // numbered buttons
    Button18 = 19,
    Button19 = 20,
    Button20 = 21,
    Button21 = 22,
    Button22 = 23,
    Button23 = 24,
    Button24 = 25,
#pragma warning restore CS1591
    /// <summary>A Home button.</summary>
    Home = 26,
    /// <summary>The extra button below the centre (Share, microphone).</summary>
    Misc1 = 27,
    /// <summary>D-pad up.</summary>
    DPadUp = 40,
    /// <summary>D-pad down.</summary>
    DPadDown = 41,
    /// <summary>D-pad left.</summary>
    DPadLeft = 42,
    /// <summary>D-pad right.</summary>
    DPadRight = 43,
    /// <summary>The left stick, left to right.</summary>
    LeftX = 60,
    /// <summary>The left stick, up and down.</summary>
    LeftY = 61,
    /// <summary>The right stick, left to right.</summary>
    RightX = 62,
    /// <summary>The right stick, up and down.</summary>
    RightY = 63,
    /// <summary>A third pair of axes, left to right.</summary>
    X3 = 64,
    /// <summary>A third pair of axes, up and down.</summary>
    Y3 = 65,
    /// <summary>The analog left trigger.</summary>
    LeftTrigger = 80,
    /// <summary>The analog right trigger.</summary>
    RightTrigger = 81,
    /// <summary>A button without a mapping.</summary>
    UnknownButton = 100,
    /// <summary>An axis without a mapping.</summary>
    UnknownAxis = 101,
    /// <summary>A hat switch without a mapping.</summary>
    UnknownDPad = 102,
    /// <summary>An element without a mapping, of unknown kind.</summary>
    Unknown = 103,
    /// <summary>Range mappings only: one axis for both triggers, left toward the minimum.</summary>
    CombinedTriggers = 120,
    /// <summary>Range mappings only: one axis for both triggers, left toward the maximum.</summary>
    CombinedTriggersReversed = 121,
    /// <summary>Range mappings only: releases the input the element last pressed (a hat at rest).</summary>
    LastValueUp = 122,
}

/// <summary>Whether an input was pressed, released or moved.</summary>
public enum InputAction
{
    /// <summary>Released.</summary>
    Released = 0,
    /// <summary>Pressed.</summary>
    Pressed = 1,
    /// <summary>An axis or trigger moved.</summary>
    Changed = 2,
}

/// <summary>The clock of a source time. Only times on the same clock compare.</summary>
public enum SourceClock
{
    /// <summary>Not known.</summary>
    Unknown = 0,
    /// <summary>mach_absolute_time, which stops while the system sleeps.</summary>
    AppleMachAbsolute = 1,
    /// <summary>GameController's lastEventTimestamp.</summary>
    AppleGameController = 2,
    /// <summary>CLOCK_MONOTONIC on Android.</summary>
    AndroidMonotonic = 3,
    /// <summary>The page's performance.now().</summary>
    BrowserPerformance = 4,
}

/// <summary>What rumble a controller supports.</summary>
[Flags]
public enum VibrationSupport
{
    /// <summary>No rumble.</summary>
    None = 0,
    /// <summary>Strengths can be set.</summary>
    Strength = 1,
    /// <summary>The weak and strong motors can be set separately.</summary>
    SeparateMotors = 2,
    /// <summary>The duration can be set.</summary>
    Duration = 4,
    /// <summary>A rumble can be stopped early.</summary>
    Stop = 8,
}

/// <summary>What a <see cref="ControllerEvent"/> reports.</summary>
public enum ControllerEventKind
{
    /// <summary>An event this version of the package does not know.</summary>
    Unknown = 0,
    /// <summary>A controller connected.</summary>
    Connected,
    /// <summary>A controller disconnected.</summary>
    Disconnected,
    /// <summary>A button or D-pad press or release, or an axis or trigger move.</summary>
    InputChanged,
    /// <summary>An element value before mapping and normalization (<see cref="FreeStickContext.RawInput"/>).</summary>
    RawInput,
    /// <summary>Events were lost because they were not read in time. Read the controllers and their
    /// input states again: connections may have been lost too.</summary>
    EventsLost,
}
