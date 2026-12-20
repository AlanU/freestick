// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
package org.freestick.flutter;

import android.app.Activity;
import android.app.Application;
import android.content.Context;
import android.hardware.input.InputManager;
import android.os.Bundle;
import android.view.KeyEvent;
import android.view.MotionEvent;

import androidx.annotation.NonNull;
import androidx.annotation.Nullable;

import io.flutter.embedding.engine.plugins.FlutterPlugin;
import io.flutter.embedding.engine.plugins.activity.ActivityAware;
import io.flutter.embedding.engine.plugins.activity.ActivityPluginBinding;
import io.flutter.plugin.common.MethodCall;
import io.flutter.plugin.common.MethodChannel;

import org.freestick.FreestickDeviceManager;

/**
 * FreeStick on Android.
 *
 * FreeStick reads controllers through Android's InputDevice API. The Dart
 * side creates FreeStick (freestick_create) on the main thread, then calls
 * "attach" here: the plugin registers FreeStick's FreestickDeviceManager for
 * controller changes and forwards input to it. Android delivers controller
 * input to the Activity only, so the app's Activity must call
 * {@link #dispatchKeyEvent} and {@link #dispatchGenericMotionEvent}.
 */
public class FreeStickPlugin implements FlutterPlugin, ActivityAware, MethodChannel.MethodCallHandler {
    private static final String CHANNEL = "org.freestick/flutter";

    /** Why the native libraries could not be loaded, or null. */
    private static final String loadFailure = loadLibraries();

    /** Set while FreeStick is attached; input is forwarded only then. */
    private static volatile FreestickDeviceManager forwarding;

    private static String loadLibraries() {
        try {
            // FreeStick implements FreestickDeviceManager's native methods.
            System.loadLibrary("FreeStick");
            System.loadLibrary("freestick_c");
            return null;
        } catch (UnsatisfiedLinkError error) {
            return error.getMessage() != null ? error.getMessage() : "the FreeStick libraries are unavailable";
        }
    }

    /**
     * Offers a key event to FreeStick. Call from Activity.dispatchKeyEvent
     * before super; true when FreeStick handled a controller key.
     */
    public static boolean dispatchKeyEvent(@NonNull KeyEvent event) {
        FreestickDeviceManager manager = forwarding;
        return manager != null && manager.handelButtonEvent(event);
    }

    /**
     * Offers a motion event to FreeStick. Call from
     * Activity.dispatchGenericMotionEvent before super; true when FreeStick
     * handled controller motion.
     */
    public static boolean dispatchGenericMotionEvent(@NonNull MotionEvent event) {
        FreestickDeviceManager manager = forwarding;
        return manager != null && manager.handelMotionEvent(event);
    }

    private MethodChannel channel;
    private InputManager inputManager;
    private FreestickDeviceManager deviceManager;
    private Activity activity;

    private final Application.ActivityLifecycleCallbacks lifecycle = new Application.ActivityLifecycleCallbacks() {
        @Override public void onActivityResumed(@NonNull Activity resumed) {
            // Controllers may have been connected or removed while paused.
            if (resumed == activity && deviceManager != null) deviceManager.syncDevices();
        }
        @Override public void onActivityCreated(@NonNull Activity a, @Nullable Bundle state) {}
        @Override public void onActivityStarted(@NonNull Activity a) {}
        @Override public void onActivityPaused(@NonNull Activity a) {}
        @Override public void onActivityStopped(@NonNull Activity a) {}
        @Override public void onActivitySaveInstanceState(@NonNull Activity a, @NonNull Bundle state) {}
        @Override public void onActivityDestroyed(@NonNull Activity a) {}
    };

    @Override
    public void onAttachedToEngine(@NonNull FlutterPluginBinding binding) {
        inputManager = (InputManager) binding.getApplicationContext().getSystemService(Context.INPUT_SERVICE);
        channel = new MethodChannel(binding.getBinaryMessenger(), CHANNEL);
        channel.setMethodCallHandler(this);
    }

    @Override
    public void onDetachedFromEngine(@NonNull FlutterPluginBinding binding) {
        detach();
        channel.setMethodCallHandler(null);
        channel = null;
        inputManager = null;
    }

    @Override
    public void onMethodCall(@NonNull MethodCall call, @NonNull MethodChannel.Result result) {
        switch (call.method) {
            case "attach":
                if (loadFailure != null) {
                    result.error("unavailable", loadFailure, null);
                    return;
                }
                attach();
                result.success(null);
                break;
            case "detach":
                detach();
                result.success(null);
                break;
            default:
                result.notImplemented();
        }
    }

    private void attach() {
        if (deviceManager != null) return;
        FreestickDeviceManager manager = new FreestickDeviceManager();
        // A null handler delivers device changes on the main thread, FreeStick's thread.
        if (inputManager != null) inputManager.registerInputDeviceListener(manager, null);
        deviceManager = manager;
        forwarding = manager;
        manager.syncDevices();
    }

    private void detach() {
        forwarding = null;
        if (deviceManager != null && inputManager != null) inputManager.unregisterInputDeviceListener(deviceManager);
        deviceManager = null;
    }

    @Override
    public void onAttachedToActivity(@NonNull ActivityPluginBinding binding) {
        activity = binding.getActivity();
        activity.getApplication().registerActivityLifecycleCallbacks(lifecycle);
    }

    @Override
    public void onDetachedFromActivityForConfigChanges() {
        onDetachedFromActivity();
    }

    @Override
    public void onReattachedToActivityForConfigChanges(@NonNull ActivityPluginBinding binding) {
        onAttachedToActivity(binding);
    }

    @Override
    public void onDetachedFromActivity() {
        if (activity != null) activity.getApplication().unregisterActivityLifecycleCallbacks(lifecycle);
        activity = null;
    }
}
