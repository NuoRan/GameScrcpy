package com.gamescrcpy.server.wrappers;

import android.annotation.SuppressLint;
import android.os.Build;
import android.os.IBinder;
import android.system.Os;
import com.gamescrcpy.server.Log;
import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.List;

public final class DisplayPower {

    private static final int POWER_MODE_OFF = 0;
    private static final int POWER_MODE_NORMAL = 2;

    interface Screen {
        String name();

        void setPowerMode(boolean on) throws ReflectiveOperationException;
    }

    interface Screens {
        List<Screen> get() throws ReflectiveOperationException;
    }

    private final Screens screens;
    private final Screen builtIn;

    DisplayPower(Screens screens, Screen builtIn) {
        this.screens = screens;
        this.builtIn = builtIn;
    }

    public static DisplayPower create() throws PlatformException {
        try {
            final Class<?> surfaceControl = Class.forName("android.view.SurfaceControl");
            final Method setPowerMode = surfaceControl.getMethod("setDisplayPowerMode", IBinder.class, int.class);
            return new DisplayPower(screens(surfaceControl, setPowerMode), builtIn(surfaceControl, setPowerMode));
        } catch (ReflectiveOperationException | RuntimeException | LinkageError e) {
            throw new PlatformException("the screen cannot be turned off here", e);
        }
    }

    public void set(boolean on) throws PlatformException {
        final List<Screen> targets;
        try {
            targets = screens.get();
        } catch (ReflectiveOperationException | RuntimeException e) {
            throw new PlatformException("cannot list the displays to turn " + (on ? "on" : "off"), e);
        }
        int switched = 0;
        Throwable failure = null;
        boolean fallbackTried = false;
        for (Screen screen : targets) {
            try {
                screen.setPowerMode(on);
                ++switched;
            } catch (ReflectiveOperationException | RuntimeException e) {
                failure = e;
                final boolean fallback = !fallbackTried && builtIn != null;
                Log.w("cannot switch " + screen.name() + (on ? " on" : " off")
                        + (fallback ? "; trying the built-in display" : ""), e);
                if (fallback) {
                    fallbackTried = true;
                    try {
                        builtIn.setPowerMode(on);
                        ++switched;
                    } catch (ReflectiveOperationException | RuntimeException fallbackFailure) {
                        failure = fallbackFailure;
                        Log.w("cannot switch the built-in display " + (on ? "on" : "off"), fallbackFailure);
                    }
                }
            }
        }
        if (targets.isEmpty() && builtIn != null) {
            try {
                builtIn.setPowerMode(on);
                ++switched;
            } catch (ReflectiveOperationException | RuntimeException e) {
                failure = e;
                Log.w("cannot switch the built-in display " + (on ? "on" : "off"), e);
            }
        }
        if (switched == 0) {
            throw new PlatformException("cannot turn the screen " + (on ? "on" : "off"), failure);
        }
    }

    private static Screens screens(Class<?> surfaceControl, Method setPowerMode) throws ReflectiveOperationException {
        if (Build.VERSION.SDK_INT < 29) {
            return List::of;
        }
        Method ids;
        Method token;
        try {
            ids = surfaceControl.getMethod("getPhysicalDisplayIds");
            token = surfaceControl.getMethod("getPhysicalDisplayToken", long.class);
        } catch (NoSuchMethodException e) {
            if (Build.VERSION.SDK_INT < 34) {
                throw e;
            }
            final Class<?> displayControl = displayControl();
            ids = displayControl.getMethod("getPhysicalDisplayIds");
            token = displayControl.getMethod("getPhysicalDisplayToken", long.class);
        }
        final Method idsMethod = ids;
        final Method tokenMethod = token;
        return () -> {
            final List<Screen> result = new ArrayList<>();
            for (long id : (long[]) idsMethod.invoke(null)) {
                result.add(screen("display " + id, setPowerMode, tokenMethod, id));
            }
            return result;
        };
    }

    @SuppressWarnings("deprecation")
    private static Screen builtIn(Class<?> surfaceControl, Method setPowerMode) {
        try {
            if (Build.VERSION.SDK_INT >= 34) {
                return screen("the built-in display", setPowerMode, surfaceControl.getMethod("getInternalDisplayToken"));
            }
            return screen("the built-in display", setPowerMode, surfaceControl.getMethod("getBuiltInDisplay", int.class),
                    0);
        } catch (NoSuchMethodException e) {
            return null;
        }
    }

    private static Screen screen(String name, Method setPowerMode, Method token, Object... tokenArguments) {
        return new Screen() {
            @Override
            public String name() {
                return name;
            }

            @Override
            public void setPowerMode(boolean on) throws ReflectiveOperationException {
                setPowerMode.invoke(null, token.invoke(null, tokenArguments), on ? POWER_MODE_NORMAL : POWER_MODE_OFF);
            }
        };
    }

    @SuppressLint({"PrivateApi", "DiscouragedPrivateApi", "SoonBlockedPrivateApi", "BlockedPrivateApi"})
    private static Class<?> displayControl() throws ReflectiveOperationException {
        final Method createClassLoader = Class.forName("com.android.internal.os.ClassLoaderFactory").getDeclaredMethod(
                "createClassLoader", String.class, String.class, String.class, ClassLoader.class, int.class,
                boolean.class, String.class);
        final ClassLoader loader = (ClassLoader) createClassLoader.invoke(null, Os.getenv("SYSTEMSERVERCLASSPATH"), null,
                null, ClassLoader.getSystemClassLoader(), 0, true, null);
        final Class<?> displayControl = loader.loadClass("com.android.server.display.DisplayControl");
        final Method loadLibrary = Runtime.class.getDeclaredMethod("loadLibrary0", Class.class, String.class);
        loadLibrary.setAccessible(true);
        loadLibrary.invoke(Runtime.getRuntime(), displayControl, "android_servers");
        return displayControl;
    }
}
