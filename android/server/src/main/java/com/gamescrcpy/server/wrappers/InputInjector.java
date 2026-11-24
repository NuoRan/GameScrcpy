package com.gamescrcpy.server.wrappers;

import android.content.Context;
import android.hardware.input.InputManager;
import android.os.Build;
import android.view.InputEvent;
import com.gamescrcpy.server.Log;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.util.function.Consumer;

public final class InputInjector {

    public static final int MODE_ASYNC = 0;
    public static final int MODE_WAIT_FOR_FINISH = 2;

    private final InputManager manager;
    private final Method inject;
    private final Method setDisplayId;
    private final Consumer<String> permissionDenied;
    private final Consumer<String> displayRefused;
    private boolean permissionReported;
    private boolean failureReported;
    private boolean displayReported;

    private InputInjector(InputManager manager, Method inject, Method setDisplayId, Consumer<String> permissionDenied,
                          Consumer<String> displayRefused) {
        this.manager = manager;
        this.inject = inject;
        this.setDisplayId = setDisplayId;
        this.permissionDenied = permissionDenied;
        this.displayRefused = displayRefused;
    }

    public static boolean canTargetDisplays() {
        return Build.VERSION.SDK_INT >= 29;
    }

    public static InputInjector create(Consumer<String> permissionDenied, Consumer<String> displayRefused)
            throws PlatformException {
        try {
            final Context context = ProcessEnvironment.context();
            InputManager manager = context != null ? context.getSystemService(InputManager.class) : null;
            if (manager == null) {
                manager = (InputManager) InputManager.class.getMethod("getInstance").invoke(null);
            }
            final Method inject = InputManager.class.getMethod("injectInputEvent", InputEvent.class, int.class);
            final Method setDisplayId = canTargetDisplays()
                    ? InputEvent.class.getMethod("setDisplayId", int.class) : null;
            return new InputInjector(manager, inject, setDisplayId, permissionDenied, displayRefused);
        } catch (ReflectiveOperationException | RuntimeException e) {
            throw new PlatformException("input injection is unavailable", e);
        }
    }

    public boolean inject(InputEvent event, int displayId, int mode) {
        try {
            if (setDisplayId != null) {
                setDisplayId.invoke(event, displayId);
            } else if (displayId != 0) {
                if (!displayReported) {
                    displayReported = true;
                    Log.w("this phone cannot send input to display " + displayId
                            + "; input for displays other than the main one is dropped");
                    displayRefused.accept("this phone cannot send input to displays other than the main one; "
                            + "touching a second display does nothing");
                }
                return false;
            }
            final boolean injected = (boolean) inject.invoke(manager, event, mode);
            if (!injected && Log.enabled(Log.Level.DEBUG)) {
                Log.d("the input dispatcher refused " + event);
            }
            return injected;
        } catch (InvocationTargetException e) {
            final Throwable cause = e.getCause() != null ? e.getCause() : e;
            if (cause instanceof SecurityException denied) {
                deny(denied);
            } else {
                reportFailure(cause);
            }
            return false;
        } catch (SecurityException denied) {
            deny(denied);
            return false;
        } catch (ReflectiveOperationException | RuntimeException e) {
            reportFailure(e);
            return false;
        }
    }

    private void deny(SecurityException denied) {
        if (!permissionReported) {
            permissionReported = true;
            permissionDenied.accept(String.valueOf(denied.getMessage()));
        }
    }

    private void reportFailure(Throwable error) {
        if (!failureReported) {
            failureReported = true;
            Log.w("the phone refuses injected input", error);
        }
    }
}
