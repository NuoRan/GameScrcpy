package com.gamescrcpy.server.device;

import com.gamescrcpy.server.Log;
import com.gamescrcpy.server.wrappers.DisplayPower;
import com.gamescrcpy.server.wrappers.PlatformException;
import java.util.List;

public final class ScreenPower {

    public interface Power {
        void set(boolean on) throws PlatformException;
    }

    private static final String OFF = "off";

    private final Power power;
    private final Journal journal;
    private boolean turnedOff;

    public ScreenPower(DisplayPower power) {
        this(power::set, new DeviceStateJournal("screen-power"));
    }

    public ScreenPower(Power power, Journal journal) {
        this.power = power;
        this.journal = journal;
        recover();
    }

    public synchronized void set(boolean on) throws PlatformException {
        if (!on && !turnedOff) {
            journal.write(List.of(OFF));
        }
        try {
            power.set(on);
        } catch (PlatformException e) {
            if (!on && !turnedOff) {
                journal.clear();
            }
            throw e;
        }
        turnedOff = !on;
        if (on) {
            journal.clear();
        }
        Log.i(on ? "screen turned on" : "screen turned off while mirroring");
    }

    public synchronized boolean off() {
        return turnedOff;
    }

    public synchronized void forget() {
        turnedOff = false;
        journal.clear();
    }

    public synchronized void restore() {
        if (!turnedOff) {
            return;
        }
        turnedOff = false;
        try {
            power.set(true);
            journal.clear();
            Log.i("screen turned back on");
        } catch (PlatformException e) {
            Log.w("cannot turn the screen back on", e);
        }
    }

    private void recover() {
        if (journal.read().isEmpty()) {
            return;
        }
        try {
            power.set(true);
            Log.w("the last session was killed before it could turn the screen back on; it is on again");
            journal.clear();
        } catch (PlatformException e) {
            Log.w("cannot turn the screen back on after a session that was killed", e);
        }
    }
}
