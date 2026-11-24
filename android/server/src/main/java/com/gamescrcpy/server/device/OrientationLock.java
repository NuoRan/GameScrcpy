package com.gamescrcpy.server.device;

import com.gamescrcpy.server.Log;
import com.gamescrcpy.server.wrappers.Displays;
import com.gamescrcpy.server.wrappers.PlatformException;
import com.gamescrcpy.server.wrappers.RotationLock;
import java.util.List;

public final class OrientationLock {

    private static final int MAIN_DISPLAY = 0;

    public interface Lock {
        boolean isFrozen(int displayId) throws PlatformException;

        int rotation(int displayId) throws PlatformException;

        void freeze(int displayId, int rotation) throws PlatformException;

        void thaw(int displayId) throws PlatformException;
    }

    private final Lock lock;
    private final Journal journal;
    private boolean locked;
    private boolean wasFrozen;
    private int wasRotation;

    public OrientationLock(RotationLock lock) {
        this(new Wrapper(lock), new DeviceStateJournal("orientation"));
    }

    public OrientationLock(Lock lock, Journal journal) {
        this.lock = lock;
        this.journal = journal;
        recover();
    }

    public synchronized void set(int mode) throws PlatformException {
        if (mode == 0) {
            restore();
            return;
        }
        if (!locked) {
            wasFrozen = lock.isFrozen(MAIN_DISPLAY);
            wasRotation = lock.rotation(MAIN_DISPLAY);
            journal.write(List.of(wasFrozen ? "1" : "0", Integer.toString(wasRotation)));
        }
        try {
            lock.freeze(MAIN_DISPLAY, mode - 1);
        } catch (PlatformException e) {
            if (!locked) {
                journal.clear();
            }
            throw e;
        }
        locked = true;
        Log.i("orientation locked at rotation " + (mode - 1));
    }

    public synchronized void restore() {
        if (!locked) {
            return;
        }
        locked = false;
        try {
            if (wasFrozen) {
                lock.freeze(MAIN_DISPLAY, wasRotation);
                Log.i("orientation given back: locked at rotation " + wasRotation);
            } else {
                lock.thaw(MAIN_DISPLAY);
                Log.i("orientation given back: following the device");
            }
            journal.clear();
        } catch (PlatformException e) {
            Log.w("cannot give the device its rotation back", e);
        }
    }

    private void recover() {
        final List<String> lines = journal.read();
        if (lines.size() != 2) {
            if (!lines.isEmpty()) {
                journal.clear();
            }
            return;
        }
        final boolean frozen = lines.get(0).equals("1");
        final int rotation;
        try {
            rotation = Integer.parseInt(lines.get(1));
        } catch (NumberFormatException e) {
            journal.clear();
            return;
        }
        try {
            if (!lock.isFrozen(MAIN_DISPLAY)) {
                Log.i("the rotation already follows the phone again, so the record of the last session is dropped");
                journal.clear();
                return;
            }
            if (frozen) {
                lock.freeze(MAIN_DISPLAY, rotation);
                Log.w("the last session was killed before it could give the rotation back; the phone is locked at "
                    + "rotation " + rotation + " again");
            } else {
                lock.thaw(MAIN_DISPLAY);
                Log.w("the last session was killed before it could give the rotation back; the phone follows its "
                    + "own rotation again");
            }
        } catch (PlatformException e) {
            Log.w("cannot give the device its rotation back after a session that was killed", e);
            return;
        }
        journal.clear();
    }

    private static final class Wrapper implements Lock {
        private final RotationLock lock;

        Wrapper(RotationLock lock) {
            this.lock = lock;
        }

        @Override
        public boolean isFrozen(int displayId) throws PlatformException {
            return lock.isFrozen(displayId);
        }

        @Override
        public int rotation(int displayId) throws PlatformException {
            final DisplaySnapshot display = Displays.get().snapshot(displayId);
            return display != null ? display.rotation() : 0;
        }

        @Override
        public void freeze(int displayId, int rotation) throws PlatformException {
            lock.freeze(displayId, rotation);
        }

        @Override
        public void thaw(int displayId) throws PlatformException {
            lock.thaw(displayId);
        }
    }
}
