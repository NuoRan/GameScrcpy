package com.gamescrcpy.server.device;

import com.gamescrcpy.server.Log;
import com.gamescrcpy.server.wrappers.PlatformException;

public final class StayAwake {

    public interface Store {
        String get() throws PlatformException;

        void put(String value) throws PlatformException;
    }

    public static final String PLUGGED_IN = "7";
    private static final String OFF = "0";

    private final Store store;
    private boolean changed;
    private String original;

    public StayAwake(Store store) {
        this.store = store;
    }

    public synchronized void set(boolean on) throws PlatformException {
        if (!on) {
            restore();
            return;
        }
        if (!changed) {
            original = store.get();
        }
        store.put(PLUGGED_IN);
        changed = true;
        Log.i("the phone stays awake while it is plugged in");
    }

    public synchronized String restore() {
        if (!changed) {
            return null;
        }
        changed = false;
        try {
            store.put(original == null ? OFF : original);
            Log.i("the phone's screen may sleep again");
            return null;
        } catch (PlatformException e) {
            Log.w("cannot give the phone its screen sleep back", e);
            return "the phone's screen-sleep setting could not be given back: " + e.getMessage();
        }
    }
}
