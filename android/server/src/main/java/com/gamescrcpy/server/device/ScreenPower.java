package com.gamescrcpy.server.device;

import com.gamescrcpy.server.Log;
import com.gamescrcpy.server.wrappers.DisplayPower;
import com.gamescrcpy.server.wrappers.PlatformException;
import java.util.List;

public final class ScreenPower {

    public interface Power {
        void set(boolean on) throws PlatformException;
    }

    public interface Journal {
        List<String> read();

        void write(String line);

        void clear();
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
        power.set(on);
        turnedOff = !on;
        if (turnedOff) {
            journal.write(OFF);
        } else {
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
        journal.clear();
        try {
            power.set(true);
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