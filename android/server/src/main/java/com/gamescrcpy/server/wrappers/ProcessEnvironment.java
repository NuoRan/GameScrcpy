package com.gamescrcpy.server.wrappers;

import android.annotation.SuppressLint;
import android.app.Application;
import android.app.Instrumentation;
import android.content.AttributionSource;
import android.content.Context;
import android.content.ContextWrapper;
import android.content.pm.ApplicationInfo;
import android.os.Build;
import android.os.Looper;
import android.os.Process;
import com.gamescrcpy.server.Log;
import java.lang.reflect.Constructor;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class ProcessEnvironment {

    public static final String SHELL_PACKAGE = "com.android.shell";

    private static Class<?> activityThreadClass;
    private static Object activityThread;
    @SuppressLint("StaticFieldLeak")
    private static Context context;
    private static final List<String> missingParts = new ArrayList<>();

    interface Step {
        void run() throws ReflectiveOperationException;
    }

    private ProcessEnvironment() {
    }

    @SuppressWarnings("deprecation")
    public static synchronized void prepare() {
        if (activityThread != null) {
            return;
        }
        Looper.prepareMainLooper();
        try {
            activityThreadClass = Class.forName("android.app.ActivityThread");
            final Constructor<?> constructor = activityThreadClass.getDeclaredConstructor();
            constructor.setAccessible(true);
            activityThread = constructor.newInstance();
            setField("sCurrentActivityThread", null, activityThread);
            setField("mSystemThread", activityThread, true);
        } catch (ReflectiveOperationException e) {
            missingParts.add("the activity thread");
            Log.w("cannot create an ActivityThread", e);
            return;
        }
        final String phone = Build.MANUFACTURER + " " + Build.MODEL;
        if (Build.VERSION.SDK_INT >= 31) {
            attempt("the configuration controller", phone, ProcessEnvironment::fillConfigurationController);
        }
        attempt("the bound application info", phone, ProcessEnvironment::fillApplicationInfo);
        final Context system = systemContext();
        if (system != null) {
            context = new ShellContext(system);
            attempt("the application object", phone, ProcessEnvironment::fillApplication);
        }
    }

    static boolean attempt(String part, String phone, Step step) {
        try {
            step.run();
            return true;
        } catch (ReflectiveOperationException | RuntimeException | LinkageError e) {
            addMissing(part);
            Log.w(part + " is missing on " + phone, e);
            return false;
        }
    }

    private static synchronized void addMissing(String part) {
        if (!missingParts.contains(part)) {
            missingParts.add(part);
        }
    }

    static synchronized void resetForTest() {
        missingParts.clear();
        activityThread = null;
        activityThreadClass = null;
        context = null;
    }

    public static synchronized List<String> missingParts() {
        return Collections.unmodifiableList(new ArrayList<>(missingParts));
    }

    public static PlatformException contextProblem(String what) {
        final StringBuilder text = new StringBuilder("the platform layer of this phone is incomplete (");
        text.append(what);
        synchronized (ProcessEnvironment.class) {
            if (!missingParts.isEmpty()) {
                text.append("; missing: ").append(String.join(", ", missingParts));
            }
        }
        return new PlatformException(text.append(')').toString());
    }

    public static synchronized Context context() {
        return context;
    }

    private static Context systemContext() {
        try {
            final Method method = activityThreadClass.getDeclaredMethod("getSystemContext");
            return (Context) method.invoke(activityThread);
        } catch (ReflectiveOperationException | RuntimeException e) {
            addMissing("the system context");
            Log.w("cannot get the system context", e);
            return null;
        }
    }

    private static void fillConfigurationController() throws ReflectiveOperationException {
        final Class<?> controllerClass = Class.forName("android.app.ConfigurationController");
        final Class<?> internalClass = Class.forName("android.app.ActivityThreadInternal");
        final Constructor<?> constructor = controllerClass.getDeclaredConstructor(internalClass);
        constructor.setAccessible(true);
        setField("mConfigurationController", activityThread, constructor.newInstance(activityThread));
    }

    private static void fillApplicationInfo() throws ReflectiveOperationException {
        final Class<?> bindDataClass = Class.forName("android.app.ActivityThread$AppBindData");
        final Constructor<?> constructor = bindDataClass.getDeclaredConstructor();
        constructor.setAccessible(true);
        final Object bindData = constructor.newInstance();
        final ApplicationInfo info = new ApplicationInfo();
        info.packageName = SHELL_PACKAGE;
        final Field appInfo = bindDataClass.getDeclaredField("appInfo");
        appInfo.setAccessible(true);
        appInfo.set(bindData, info);
        setField("mBoundApplication", activityThread, bindData);
    }

    private static void fillApplication() throws ReflectiveOperationException {
        final Application application = Instrumentation.newApplication(Application.class, context);
        setField("mInitialApplication", activityThread, application);
    }

    private static void setField(String name, Object target, Object value) throws ReflectiveOperationException {
        final Field field = activityThreadClass.getDeclaredField(name);
        field.setAccessible(true);
        field.set(target, value);
    }

    private static final class ShellContext extends ContextWrapper {

        ShellContext(Context base) {
            super(base);
        }

        @Override
        public String getPackageName() {
            return SHELL_PACKAGE;
        }

        @Override
        public String getOpPackageName() {
            return SHELL_PACKAGE;
        }

        @SuppressLint("NewApi")
        @Override
        public AttributionSource getAttributionSource() {
            return new AttributionSource.Builder(Process.SHELL_UID).setPackageName(SHELL_PACKAGE).build();
        }

        @Override
        public Context getApplicationContext() {
            return this;
        }
    }
}
