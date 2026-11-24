package com.gamescrcpy.server.device;

import com.gamescrcpy.server.Log;
import com.gamescrcpy.server.wrappers.PlatformException;
import java.util.List;

public final class ShowTouches {

    public interface Store {
        String get() throws PlatformException;

        void put(String value) throws PlatformException;
    }

    private static final String ON = "1";
    private static final String OFF = "0";

    private final Store store;
    private final Journal journal;
    private boolean changed;
    private String original;

    public ShowTouches(Store store) {
        this(store, new DeviceStateJournal("show-touches"));
    }

    public ShowTouches(Store store, Journal journal) {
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
            journal.write(List.of(original == null ? "" : original, ON));
        }
        try {
            store.put(ON);
        } catch (PlatformException e) {
            if (!changed) {
                journal.clear();
            }
            throw e;
        }
        changed = true;
        Log.i("touches are shown on the phone for a latency measurement");
    }

    public synchronized String restore() {
        if (!changed) {
            return null;
        }
        changed = false;
        try {
            store.put(original == null ? OFF : original);
            journal.clear();
            Log.i("the phone's touch display is given back");
            return null;
        } catch (PlatformException e) {
            Log.w("cannot give the phone its touch display back", e);
            return "the phone's touch display could not be given back: " + e.getMessage();
        }
    }

    private void recover() {
        final List<String> lines = journal.read();
        if (lines.size() != 2 || !lines.get(1).equals(ON)) {
            if (!lines.isEmpty()) {
                journal.clear();
            }
            return;
        }
        try {
            final String now = store.get();
            if (now == null || !now.equals(ON)) {
                Log.i("the phone's touch display was already given back: it is " + now);
                journal.clear();
                return;
            }
            final String before = lines.get(0).isEmpty() ? OFF : lines.get(0);
            store.put(before);
            Log.w("the last session was killed before it could give the phone's touch display back; it is "
                + before + " again");
            journal.clear();
        } catch (PlatformException e) {
            Log.w("cannot give the phone its touch display back after a session that was killed", e);
        }
    }
}
