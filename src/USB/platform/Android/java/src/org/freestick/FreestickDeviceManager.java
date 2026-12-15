/**************************************************************************
Created by Alan Uthoff on 10/8/2013
Copyright (C) 2013.

This Code is free software; you can redistribute it and/or
modify it under the terms of the zlib/libpng License as published
by the Free Software Foundation; either
version 2.1 of the License, or (at your option) any later version.
This software is provided 'as-is', without any express or implied warranty.

In no event will the authors be held liable for any damages arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute
it freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented;
you must not claim that you wrote the original software.
If you use this software in a product, an acknowledgment
in the product documentation would be appreciated but is not required.

2. Altered source versions must be plainly marked as such,
and must not be misrepresented as being the original software.

3. This notice may not be removed or altered from any source distribution.
 **************************************************************************/

package org.freestick;

import android.hardware.input.InputManager;
import android.os.Build;
import android.os.CombinedVibration;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.os.VibratorManager;
import android.util.Log;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;

import java.util.ArrayList;
import java.util.HashSet;

public class FreestickDeviceManager implements InputManager.InputDeviceListener {

    static {
        // System.loadLibrary("gnustl_shared");
        // System.loadLibrary("FreeStick"); // Load native library at runtime
    }

    public native void gamepadWasAdded(int deviceid);

    // Altered (2026-12): adds a controller with what InputDevice reports.
    // axisRanges holds (axis, min, max) triples; motorCount is the number of
    // vibration motors.
    public native void gamepadWasAddedWithInfo(int deviceid, String name, int vendorId,
            int productId, int[] keyCodes, float[] axisRanges, int motorCount);

    public native void gamepadWasRemoved(int deviceid);

    public native boolean gamepadDeviceUpdate(int deviceid, int code, int type, float value,
            int min, int max);

    // Altered (2026-12): the same, with when Android received the input
    // (CLOCK_MONOTONIC nanoseconds) and the resolution of that time.
    public native boolean gamepadDeviceUpdateTimed(int deviceid, int code, int type, float value,
            int min, int max, long eventTimeNanos, int resolutionNanos);

    // Nanosecond event times exist for motion events from API 34; below that,
    // and for key events, the time is in milliseconds.
    private static long motionEventNanos(MotionEvent event, int historyPos) {
        if (Build.VERSION.SDK_INT >= 34) {
            return historyPos < 0 ? event.getEventTimeNanos()
                    : event.getHistoricalEventTimeNanos(historyPos);
        }
        return (historyPos < 0 ? event.getEventTime()
                : event.getHistoricalEventTime(historyPos)) * 1000000L;
    }

    private static int motionEventResolutionNanos() {
        return Build.VERSION.SDK_INT >= 34 ? 1 : 1000000;
    }

    public native void updateJoystickConnectedStatus();

    // Altered (2026-12): per-event logging ran at warning level for every key
    // and motion event. It is off unless enabled here.
    private static final boolean LOG_EVENTS = false;

    // Altered (2026-12): controllers reported to native code and not yet
    // removed, so syncDevices can report the ones that went away. Main thread only.
    private final HashSet<Integer> knownDevices = new HashSet<Integer>();

    public FreestickDeviceManager() {
        Log.w("FreeStick Device", "Was Created");
    }

    // Altered (2026-12): only controllers are added (any input device used to
    // be), and they are added with their IDs, keys and axes.
    @Override
    public void onInputDeviceAdded(int deviceid) {
        Log.w("FreeStick Device", "gamepadWasAdded " + deviceid);
        InputDevice device = InputDevice.getDevice(deviceid);
        if (isController(device) && knownDevices.add(deviceid)) {
            addController(device);
        }
    }

    @Override
    public void onInputDeviceRemoved(int deviceId) {
        Log.w("FreeStick Device", "onInputDeviceRemoved");
        knownDevices.remove(deviceId);
        gamepadWasRemoved(deviceId);
    }

    // Altered (2026-12): this callback was empty.
    @Override
    public void onInputDeviceChanged(int deviceId) {
        Log.w("FreeStick", "onInputDeviceChanged");
        syncDevices();
    }

    // Altered (2026-12): adds connected controllers not yet reported and removes
    // reported ones that are gone, for example after the app was paused.
    public void syncDevices() {
        HashSet<Integer> present = new HashSet<Integer>();
        for (int id : InputDevice.getDeviceIds()) {
            InputDevice device = InputDevice.getDevice(id);
            if (isController(device)) {
                present.add(id);
                if (knownDevices.add(id)) {
                    addController(device);
                }
            }
        }
        for (Integer id : new ArrayList<Integer>(knownDevices)) {
            if (!present.contains(id)) {
                knownDevices.remove(id);
                gamepadWasRemoved(id);
            }
        }
    }

    private static boolean isController(InputDevice device) {
        if (device == null || device.isVirtual()) {
            return false;
        }
        int sources = device.getSources();
        String name = device.getName();
        // This is the only way to not have HDMI deck devices added with sdk 13
        return (((sources & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD)
                || ((sources & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK)
                || ((sources & InputDevice.SOURCE_DPAD) == InputDevice.SOURCE_DPAD))
                && !name.contains("HDMI") && !name.contains("amazon-cec");
    }

    // Gamepad buttons and D-pad keys, the keys a controller can report.
    private static final int[] CONTROLLER_KEYS = controllerKeys();

    private static int[] controllerKeys() {
        ArrayList<Integer> keys = new ArrayList<Integer>();
        for (int code = 0; code <= KeyEvent.getMaxKeyCode(); code++) {
            if (KeyEvent.isGamepadButton(code)
                    || (code >= KeyEvent.KEYCODE_DPAD_UP && code <= KeyEvent.KEYCODE_DPAD_CENTER)) {
                keys.add(code);
            }
        }
        int[] result = new int[keys.size()];
        for (int i = 0; i < result.length; i++) {
            result[i] = keys.get(i);
        }
        return result;
    }

    private void addController(InputDevice device) {
        boolean[] has = device.hasKeys(CONTROLLER_KEYS);
        ArrayList<Integer> keys = new ArrayList<Integer>();
        for (int i = 0; i < CONTROLLER_KEYS.length; i++) {
            if (has[i]) {
                keys.add(CONTROLLER_KEYS[i]);
            }
        }
        int[] keyCodes = new int[keys.size()];
        for (int i = 0; i < keyCodes.length; i++) {
            keyCodes[i] = keys.get(i);
        }

        ArrayList<Float> ranges = new ArrayList<Float>();
        HashSet<Integer> axes = new HashSet<Integer>();
        for (InputDevice.MotionRange range : device.getMotionRanges()) {
            if (range.isFromSource(InputDevice.SOURCE_CLASS_JOYSTICK) && axes.add(range.getAxis())) {
                ranges.add((float) range.getAxis());
                ranges.add(range.getMin());
                ranges.add(range.getMax());
            }
        }
        float[] axisRanges = new float[ranges.size()];
        for (int i = 0; i < axisRanges.length; i++) {
            axisRanges[i] = ranges.get(i);
        }

        gamepadWasAddedWithInfo(device.getId(), device.getName(), device.getVendorId(),
                device.getProductId(), keyCodes, axisRanges, motorCount(device));
    }

    // Altered (2026-12): the controller's vibration motors. VibratorManager
    // (API 31) lists each motor; before that a controller has one Vibrator.
    @SuppressWarnings("deprecation") // getVibrator and vibrate(long), used below API 31 and 26
    private static int motorCount(InputDevice device) {
        if (Build.VERSION.SDK_INT >= 31) {
            return device.getVibratorManager().getVibratorIds().length;
        }
        Vibrator vibrator = device.getVibrator();
        return vibrator != null && vibrator.hasVibrator() ? 1 : 0;
    }

    // Altered (2026-12): called from native code (FSAndroidJoystick) on the
    // main thread. Strengths are 0 to 1 and milliseconds 0 stops. With two
    // motors the first is the strong (low-frequency) motor and the second the
    // weak one, the order Android uses for controller rumble; one motor uses
    // the stronger value. Needs the VIBRATE permission.
    @SuppressWarnings("deprecation") // getVibrator and vibrate(long), used below API 31 and 26
    public static boolean vibrate(int deviceId, float weak, float strong, int milliseconds) {
        InputDevice device = InputDevice.getDevice(deviceId);
        if (device == null) {
            return false;
        }
        if (Build.VERSION.SDK_INT >= 31) {
            VibratorManager manager = device.getVibratorManager();
            int[] ids = manager.getVibratorIds();
            if (ids.length == 0) {
                return false;
            }
            int strongAmplitude = amplitude(ids.length > 1 ? strong : Math.max(weak, strong));
            int weakAmplitude = ids.length > 1 ? amplitude(weak) : 0;
            if (milliseconds <= 0 || (strongAmplitude == 0 && weakAmplitude == 0)) {
                manager.cancel();
                return true;
            }
            CombinedVibration.ParallelCombination motors = CombinedVibration.startParallel();
            if (strongAmplitude > 0) {
                motors.addVibrator(ids[0], VibrationEffect.createOneShot(milliseconds, strongAmplitude));
            }
            if (weakAmplitude > 0) {
                motors.addVibrator(ids[1], VibrationEffect.createOneShot(milliseconds, weakAmplitude));
            }
            manager.vibrate(motors.combine());
            return true;
        }
        Vibrator vibrator = device.getVibrator();
        if (vibrator == null || !vibrator.hasVibrator()) {
            return false;
        }
        int amplitude = amplitude(Math.max(weak, strong));
        if (milliseconds <= 0 || amplitude == 0) {
            vibrator.cancel();
            return true;
        }
        if (Build.VERSION.SDK_INT >= 26) {
            vibrator.vibrate(VibrationEffect.createOneShot(milliseconds,
                    vibrator.hasAmplitudeControl() ? amplitude : VibrationEffect.DEFAULT_AMPLITUDE));
        } else {
            vibrator.vibrate(milliseconds);
        }
        return true;
    }

    // A strength from 0 to 1 as a vibration amplitude from 1 to 255; 0 is off.
    private static int amplitude(float strength) {
        if (!(strength > 0)) {
            return 0;
        }
        return Math.max(1, Math.min(255, Math.round(strength * 255)));
    }

    // taken from google's example
    // http://developer.android.com/training/game-controllers/controller-input.html
    private static float getCenteredAxis(MotionEvent event, InputDevice device, int axis,
            int historyPos) {
        if (device == null) {
            return 0;
        }
        final InputDevice.MotionRange range = device.getMotionRange(axis, event.getSource());

        // A joystick at rest does not always report an absolute position of
        // (0,0). Use the getFlat() method to determine the range of values
        // bounding the joystick axis center.
        if (range != null) {
            float flat = range.getFlat();
            if (flat == 0.0f) {
                flat = 0.004f;
            }
            final float value = historyPos < 0 ? event.getAxisValue(axis) : event
                    .getHistoricalAxisValue(axis, historyPos);

            // Ignore axis values that are within the 'flat' region of the
            // joystick axis center.
            if (Math.abs(value) > flat) {
                return value;
            }
        }
        return 0;
    }

    // Altered (2026-12): axes the device has no range for are skipped. They read
    // 0, and several axes share one control (LTRIGGER and BRAKE are both the
    // left trigger), so a missing axis reset that control on every event.
    private boolean processAxisEvent(MotionEvent event, int hIndex, int motion_axis) {
        if (LOG_EVENTS) {
            Log.w("FreeStick", "processAxisEvent" + motion_axis);
        }

        InputDevice eventDevice = event.getDevice();
        if (eventDevice == null || eventDevice.getMotionRange(motion_axis) == null) {
            return false;
        }
        if (motion_axis == MotionEvent.AXIS_X || motion_axis == MotionEvent.AXIS_Y
                || motion_axis == MotionEvent.AXIS_Z || motion_axis == MotionEvent.AXIS_RZ) {
            float axis = FreestickDeviceManager.getCenteredAxis(event, eventDevice, motion_axis,
                    hIndex);
            // if (axis != 0) {
            gamepadDeviceUpdateTimed(event.getDeviceId(), motion_axis, 3, axis, -1, 1,
                    motionEventNanos(event, hIndex), motionEventResolutionNanos());
            // }
        } else {
            final float value = hIndex < 0 ? event.getAxisValue(motion_axis) : event
                    .getHistoricalAxisValue(motion_axis, hIndex);

            gamepadDeviceUpdateTimed(event.getDeviceId(), motion_axis, 3, value, -1, 1,
                    motionEventNanos(event, hIndex), motionEventResolutionNanos());

        }
        return true;
    }

    public boolean handelMotionEvent(MotionEvent event) {
        boolean handed = false;
        if (((event.getSource() & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD)
                || ((event.getSource() & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK)
                || ((event.getSource() & InputDevice.SOURCE_DPAD) == InputDevice.SOURCE_DPAD)
                && (event.getAction() == MotionEvent.ACTION_MOVE))
        // if (((event.getSource() & InputDevice.SOURCE_CLASS_JOYSTICK) != 0)
        {
            if (LOG_EVENTS) {
                Log.w("FreeStick", "handelMotionEvent : " + event.toString());
            }
            InputDevice eventDevice = event.getDevice();
            final int historySize = event.getHistorySize();
            final int pointerCount = event.getPointerCount();
            for (int hIndex = 0; hIndex < historySize; hIndex++) {
                handed = this.processAxisEvent(event, hIndex, MotionEvent.AXIS_X) || handed;
                handed = this.processAxisEvent(event, hIndex, MotionEvent.AXIS_Z) || handed;
                handed = this.processAxisEvent(event, hIndex, MotionEvent.AXIS_RZ) || handed;
                handed = this.processAxisEvent(event, hIndex, MotionEvent.AXIS_Y) || handed;

                handed = this.processAxisEvent(event, hIndex, MotionEvent.AXIS_RTRIGGER) || handed;
                handed = this.processAxisEvent(event, hIndex, MotionEvent.AXIS_THROTTLE) || handed;
                handed = this.processAxisEvent(event, hIndex, MotionEvent.AXIS_GAS) || handed;

                handed = this.processAxisEvent(event, hIndex, MotionEvent.AXIS_LTRIGGER) || handed;
                handed = this.processAxisEvent(event, hIndex, MotionEvent.AXIS_BRAKE) || handed;

                handed = this.processAxisEvent(event, hIndex, MotionEvent.AXIS_HAT_X) || handed;
                handed = this.processAxisEvent(event, hIndex, MotionEvent.AXIS_HAT_Y) || handed;

            }

            handed = this.processAxisEvent(event, -1, MotionEvent.AXIS_X) || handed;
            handed = this.processAxisEvent(event, -1, MotionEvent.AXIS_Z) || handed;
            handed = this.processAxisEvent(event, -1, MotionEvent.AXIS_RZ) || handed;
            handed = this.processAxisEvent(event, -1, MotionEvent.AXIS_Y) || handed;

            handed = this.processAxisEvent(event, -1, MotionEvent.AXIS_RTRIGGER) || handed;
            handed = this.processAxisEvent(event, -1, MotionEvent.AXIS_THROTTLE) || handed;
            handed = this.processAxisEvent(event, -1, MotionEvent.AXIS_GAS) || handed;

            handed = this.processAxisEvent(event, -1, MotionEvent.AXIS_LTRIGGER) || handed;
            handed = this.processAxisEvent(event, -1, MotionEvent.AXIS_BRAKE) || handed;

            handed = this.processAxisEvent(event, -1, MotionEvent.AXIS_HAT_X) || handed;
            handed = this.processAxisEvent(event, -1, MotionEvent.AXIS_HAT_Y) || handed;

        }
        return handed;

    }

    public boolean handelButtonEvent(KeyEvent event) {
        if (event.getAction() == KeyEvent.ACTION_UP || event.getAction() == KeyEvent.ACTION_DOWN) {
            if (LOG_EVENTS) {
                Log.w("FreeStick", "handelButtonEvent : " + event.toString());
            }
            float value = event.getAction();
            int code = event.getKeyCode();
            boolean handled = gamepadDeviceUpdateTimed(event.getDeviceId(), code, 2, value, 0, 1,
                    event.getEventTime() * 1000000L, 1000000);
            if (handled) {
                return true;
            }

        }
        return false;
    }

    // Altered (2026-12): uses syncDevices, which also reports removals and
    // skips devices that disappear during the scan.
    public void checkForNewJoysticks(InputManager inputManger) {
        if (inputManger != null) {
            syncDevices();
        }
    }

    /*
     * c++ for handelButtonEvent void ProcessInputEvent(AInputEvent * event) {
     * int32_t type = AInputEvent_getType(event); if(type ==
     * AINPUT_EVENT_TYPE_KEY) { int32_t action = AKeyEvent_getAction(event);
     * if(action == AKEY_EVENT_ACTION_UP || action == AKEY_EVENT_ACTION_DOWN) {
     * float value = (float) action; int code = AKeyEvent_getKeyCode(event);
     * int32_t deviceID = AInputEvent_getDeviceId(event);
     * JNIBridge::updateValue(deviceID, code, 0, value,0,1); } } }
     */

}
