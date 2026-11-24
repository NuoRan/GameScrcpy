package com.gamescrcpy.server.device;

import com.gamescrcpy.server.Log;
import com.gamescrcpy.server.wrappers.PlatformException;
import java.util.List;

public final class StayAwake {

    public interface Store {
        String get() throws PlatformException;

        void put(String value) throws PlatformException;
    }

    public static final String PLUGGED_IN = "7";
    private static final String OFF = "0";

    private final Store store;
    private final Journal journal;
    private boolean changed;
    private String original;

    public StayAwake(Store store) {
        this(store, new DeviceStateJournal("stay-awake"));
    }

    public StayAwake(Store store, Journal journal) {
        this.store = store;
        this.journal = journal;
        recover();
    }

    public synchronized void set(boolean on) throws PlatformException {
        if (!on) {
            restore();
            return;
        }
        if (!changed) {
            original = store.get();
            journal.write(List.of(original == null ? "" : original, PLUGGED_IN));
        }
        try {
            store.put(PLUGGED_IN);
        } catch (PlatformException e) {
            if (!changed) {
                journal.clear();
            }
            throw e;
        }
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
            journal.clear();
            Log.i("the phone's screen may sleep again");
            return null;
        } catch (PlatformException e) {
            Log.w("cannot give the phone its screen sleep back", e);
            return "the phone's screen-sleep setting could not be given back: " + e.getMessage();
        }
    }

    private void recover() {
        final List<String> lines = journal.read();
        if (lines.size() != 2 || !lines.get(1).equals(PLUGGED_IN)) {
            if (!lines.isEmpty()) {
                journal.clear();
            }
            return;
        }
        try {
            final String now = store.get();
            if (now == null || !now.equals(PLUGGED_IN)) {
                Log.i("the phone's screen sleep was already put back: it is " + now);
                journal.clear();
                return;
            }
            final String before = lines.get(0).isEmpty() ? OFF : lines.get(0);
            store.put(before);
            Log.w("the last session was killed before it could give the phone its screen sleep back; it is "
                + before + " again");
            journal.clear();
        } catch (PlatformException e) {
            Log.w("cannot give the phone its screen sleep back after a session that was killed", e);
        }
    }
}
