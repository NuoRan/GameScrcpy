package com.gamescrcpy.server.video;

import com.gamescrcpy.server.Log;
import java.util.ArrayList;
import java.util.List;

final class Releases {

    private final String owner;
    private final List<String> problems = new ArrayList<>();

    Releases(String owner) {
        this.owner = owner;
    }

    void run(String what, Runnable step) {
        try {
            step.run();
        } catch (RuntimeException e) {
            problems.add(what + " (" + e + ")");
        }
    }

    boolean failed() {
        return !problems.isEmpty();
    }

    String description() {
        return String.join(", ", problems);
    }

    void log() {
        if (!problems.isEmpty()) {
            Log.w(owner + ": parts of it could not be released: " + description());
        }
    }
}