package com.gamescrcpy.server.wrappers;

import android.content.Context;
import android.hardware.display.DisplayManager;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.PowerManager;
import com.gamescrcpy.server.device.ScreenStateReporter;

public final class ScreenStateWatcher implements ScreenStateReporter.Platform {

    private final DisplayManager displays;
    private final PowerManager power;
    private final DisplayManager.DisplayListener listener = new DisplayManager.DisplayListener() {
        @Override
        public void onDisplayAdded(int displayId) {
        }

        @Override
        public void onDisplayRemoved(int displayId) {
        }

        @Override
        public void onDisplayChanged(int displayId) {
            final Runnable callback = onChange;
            if (callback != null) {
                callback.run();
            }
        }
    };
    private HandlerThread thread;
    private volatile Runnable onChange;

    private ScreenStateWatcher(DisplayManager displays, PowerManager power) {
        this.displays = displays;
        this.power = power;
    }

    public static ScreenStateWatcher create() throws PlatformException {
        final Context context = ProcessEnvironment.context();
        if (context == null) {
            throw ProcessEnvironment.contextProblem("the screen state needs a context");
        }
        final DisplayManager displays = context.getSystemService(DisplayManager.class);
        final PowerManager power = context.getSystemService(PowerManager.class);
        if (displays == null || power == null) {
            throw new PlatformException("the display or the power service is not available");
        }
        return new ScreenStateWatcher(displays, power);
    }

    @Override
    public boolean interactive() {
        return power.isInteractive();
    }

    @Override
    public void watch(Runnable callback) throws PlatformException {
        onChange = callback;
        final HandlerThread created = new HandlerThread("gs-screen");
        created.start();
        thread = created;
        try {
            displays.registerDisplayListener(listener, new Handler(created.getLooper()));
        } catch (RuntimeException e) {
            created.quitSafely();
            thread = null;
            throw new PlatformException("cannot listen for display changes", e);
        }
    }

    @Override
    public void close() {
        onChange = null;
        try {
            displays.unregisterDisplayListener(listener);
        } catch (RuntimeException ignored) {
        }
        final HandlerThread created = thread;
        thread = null;
        if (created != null) {
            created.quitSafely();
        }
    }
}
