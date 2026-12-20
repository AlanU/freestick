package io.github.alanu.freestick_example;

import android.view.KeyEvent;
import android.view.MotionEvent;

import io.flutter.embedding.android.FlutterActivity;

import org.freestick.flutter.FreeStickPlugin;

public class MainActivity extends FlutterActivity {
    // Android delivers controller input to the Activity: offer it to FreeStick first.
    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        return FreeStickPlugin.dispatchKeyEvent(event) || super.dispatchKeyEvent(event);
    }

    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent event) {
        return FreeStickPlugin.dispatchGenericMotionEvent(event) || super.dispatchGenericMotionEvent(event);
    }
}
