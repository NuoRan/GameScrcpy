package com.gamescrcpy.server.input;

import com.gamescrcpy.server.Log;
import java.util.function.Consumer;
import java.util.function.LongSupplier;

public final class InjectionReports {

    static final long INTERVAL_MS = 10_000;

    private final Consumer<String> report;
    private final LongSupplier clock;
    private int refused;
    private long lastReportMs;
    private boolean reported;

    public InjectionReports(Consumer<String> report, LongSupplier clock) {
        this.report = report;
        this.clock = clock;
    }

    public boolean check(boolean injected) {
        if (injected) {
            return true;
        }
        ++refused;
        final long now = clock.getAsLong();
        if (reported && now - lastReportMs < INTERVAL_MS) {
            return false;
        }
        final String message = "the phone refused " + refused + (refused == 1 ? " input event" : " input events");
        Log.w(message);
        report.accept(message);
        refused = 0;
        lastReportMs = now;
        reported = true;
        return false;
    }

    public void lostOnRelease(int fingers, java.util.List<Integer> keys, boolean back) {
        final java.util.List<String> held = new java.util.ArrayList<>();
        if (fingers > 0) {
            held.add(fingers + (fingers == 1 ? " finger" : " fingers"));
        }
        if (!keys.isEmpty()) {
            held.add(keys.size() == 1 ? "key " + keys.get(0) : "keys " + keys);
        }
        if (back) {
            held.add("back");
        }
        final String message = "the phone did not take the release of " + String.join(", ", held)
                + " when the computer went away; it may still hold "
                + (held.size() == 1 ? "it" : "them") + " down";
        Log.w(message);
        report.accept(message);
    }
}
