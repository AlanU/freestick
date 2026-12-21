// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
package org.freestick.godot;

import android.app.Activity;
import android.content.Context;
import android.hardware.input.InputManager;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.Window;

import org.freestick.FreestickDeviceManager;
import org.godotengine.godot.Godot;
import org.godotengine.godot.plugin.GodotPlugin;
import org.godotengine.godot.plugin.UsedByGodot;

/**
 * FreeStick for Godot on Android: brings controller changes and input to
 * FreeStick, which reads controllers through Android's InputDevice API.
 *
 * Android delivers input to the Activity's window on the main thread. The
 * plugin looks at it there, before Godot, so games need no Activity of their
 * own. Godot still receives everything. FreeStick runs on Godot's render
 * thread, where scripts run: input is copied and passed on to it.
 */
public class FreeStickPlugin extends GodotPlugin {
    private InputManager inputManager; // main thread
    private Window window; // main thread

    /** Set while a FreeStick node runs; input is copied only then. */
    private volatile boolean attached;
    private FreestickDeviceManager deviceManager; // render thread

    private final InputManager.InputDeviceListener deviceListener = new InputManager.InputDeviceListener() {
        @Override public void onInputDeviceAdded(int deviceId) {
            forward(() -> deviceManager.onInputDeviceAdded(deviceId));
        }
        @Override public void onInputDeviceRemoved(int deviceId) {
            forward(() -> deviceManager.onInputDeviceRemoved(deviceId));
        }
        @Override public void onInputDeviceChanged(int deviceId) {
            forward(() -> deviceManager.onInputDeviceChanged(deviceId));
        }
    };

    public FreeStickPlugin(Godot godot) {
        super(godot);
    }

    @Override
    public String getPluginName() {
        return "FreeStickAndroid"; // Not FreeStick: that is the node's class.
    }

    /** Called by the FreeStick node, on the render thread, when it starts. */
    @UsedByGodot
    public void attach() {
        // The GDExtension is loaded already. Loading it here too lets Java
        // find FreestickDeviceManager's native methods in it.
        System.loadLibrary("freestick.android");
        // A new one: it reports the connected controllers again.
        deviceManager = new FreestickDeviceManager();
        attached = true;
        deviceManager.syncDevices();
    }

    /** Called by the last FreeStick node, on the render thread, when it stops. */
    @UsedByGodot
    public void detach() {
        attached = false;
        deviceManager = null;
    }

    private void forward(Runnable action) {
        if (!attached) return;
        runOnRenderThread(() -> {
            if (deviceManager != null) action.run();
        });
    }

    @Override
    public View onMainCreate(Activity activity) {
        inputManager = (InputManager) activity.getSystemService(Context.INPUT_SERVICE);
        // A null handler: the main thread.
        if (inputManager != null) inputManager.registerInputDeviceListener(deviceListener, null);
        watch(activity);
        return super.onMainCreate(activity);
    }

    @Override
    public void onMainResume() {
        super.onMainResume();
        watch(getActivity());
        // Controllers may have been connected or removed while paused.
        forward(() -> deviceManager.syncDevices());
    }

    @Override
    public void onMainDestroy() {
        if (inputManager != null) inputManager.unregisterInputDeviceListener(deviceListener);
        inputManager = null;
        if (window != null && window.getCallback() instanceof WindowWatcher) {
            window.setCallback(((WindowWatcher) window.getCallback()).next);
        }
        window = null;
        super.onMainDestroy();
    }

    private void watch(Activity activity) {
        if (activity == null) return;
        window = activity.getWindow();
        Window.Callback callback = window.getCallback();
        if (callback == null || callback instanceof WindowWatcher) return;
        window.setCallback(new WindowWatcher(callback) {
            @Override public boolean dispatchKeyEvent(KeyEvent event) {
                // A held button repeats; a game wants one press. KeyEvents do not change.
                if (event.getRepeatCount() == 0 && isController(event.getSource())) {
                    forward(() -> deviceManager.handelButtonEvent(event));
                }
                return super.dispatchKeyEvent(event);
            }
            @Override public boolean dispatchGenericMotionEvent(MotionEvent event) {
                if (attached && isController(event.getSource())) {
                    MotionEvent copy = MotionEvent.obtain(event); // Android reuses the original.
                    forward(() -> {
                        deviceManager.handelMotionEvent(copy);
                        copy.recycle();
                    });
                }
                return super.dispatchGenericMotionEvent(event);
            }
        });
    }

    private static boolean isController(int source) {
        return (source & android.view.InputDevice.SOURCE_GAMEPAD) == android.view.InputDevice.SOURCE_GAMEPAD
                || (source & android.view.InputDevice.SOURCE_JOYSTICK) == android.view.InputDevice.SOURCE_JOYSTICK
                || (source & android.view.InputDevice.SOURCE_DPAD) == android.view.InputDevice.SOURCE_DPAD;
    }
}
