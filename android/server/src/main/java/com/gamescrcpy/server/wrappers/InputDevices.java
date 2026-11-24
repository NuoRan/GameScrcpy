package com.gamescrcpy.server.wrappers;

import android.content.Context;
import android.hardware.input.InputManager;
import android.os.Handler;
import android.os.Looper;
import android.view.InputDevice;
import com.gamescrcpy.server.Log;
import java.util.ArrayList;
import java.util.List;
import java.util.function.Consumer;

public final class InputDevices {

    public record Device(int id, int vendorId, int productId) {
    }

    public enum Vibration { PRESENT, ABSENT, UNKNOWN }

    private final InputManager manager;

    private InputDevices(InputManager manager) {
        this.manager = manager;
    }

    public static InputDevices create() throws PlatformException {
        try {
            final Context context = ProcessEnvironment.context();
            InputManager manager = context != null ? context.getSystemService(InputManager.class) : null;
            if (manager == null) {
                manager = (InputManager) InputManager.class.getMethod("getInstance").invoke(null);
            }
            if (manager == null) {
                throw new PlatformException("the input manager is not running");
            }
            return new InputDevices(manager);
        } catch (ReflectiveOperationException | RuntimeException e) {
            throw new PlatformException("input devices cannot be listed", e);
        }
    }

    public List<Device> list() {
        final List<Device> devices = new ArrayList<>();
        for (int id : manager.getInputDeviceIds()) {
            final Device device = device(id);
            if (device != null) {
                devices.add(device);
            }
        }
        return devices;
    }

    public AutoCloseable watch(Consumer<Device> added) {
        final InputManager.InputDeviceListener listener = new InputManager.InputDeviceListener() {
            @Override
            public void onInputDeviceAdded(int deviceId) {
                report(deviceId, added);
            }

            @Override
            public void onInputDeviceRemoved(int deviceId) {
            }

            @Override
            public void onInputDeviceChanged(int deviceId) {
                report(deviceId, added);
            }
        };
        manager.registerInputDeviceListener(listener, new Handler(Looper.getMainLooper()));
        return () -> manager.unregisterInputDeviceListener(listener);
    }

    private void report(int deviceId, Consumer<Device> added) {
        final Device device = device(deviceId);
        if (device != null) {
            added.accept(device);
        }
    }

    private Device device(int id) {
        final InputDevice device = manager.getInputDevice(id);
        return device != null ? new Device(id, device.getVendorId(), device.getProductId()) : null;
    }

    @SuppressWarnings("deprecation")
    public Vibration vibrates(int id) {
        final InputDevice device = manager.getInputDevice(id);
        if (device == null) {
            Log.w("input device " + id + " is gone, so its vibrator cannot be read");
            return Vibration.UNKNOWN;
        }
        try {
            return device.getVibrator().hasVibrator() ? Vibration.PRESENT : Vibration.ABSENT;
        } catch (RuntimeException e) {
            Log.w("cannot read whether input device " + id + " vibrates", e);
            return Vibration.UNKNOWN;
        }
    }
}
