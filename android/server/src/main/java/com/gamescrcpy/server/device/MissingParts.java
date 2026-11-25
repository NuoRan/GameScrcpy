package com.gamescrcpy.server.device;

import com.gamescrcpy.protocol.Enums.ErrorCode;
import com.gamescrcpy.protocol.Enums.NoticeTopic;
import com.gamescrcpy.server.Log;
import java.util.ArrayList;
import java.util.List;

public final class MissingParts {

    public interface Sink {
        void report(NoticeTopic topic, ErrorCode code, String message);
    }

    private record Part(NoticeTopic topic, ErrorCode code, String message) {
    }

    private final Sink sink;
    private final List<Part> parts = new ArrayList<>();
    private int told;

    public MissingParts(Sink sink) {
        this.sink = sink;
    }

    public synchronized void add(NoticeTopic topic, ErrorCode code, String message, Throwable cause) {
        if (cause == null) {
            Log.w(message);
        } else {
            Log.w(message, cause);
        }
        parts.add(new Part(topic, code, message));
    }

    public synchronized void beginSession() {
        told = 0;
    }

    public void report() {
        final List<Part> telling;
        synchronized (this) {
            if (told >= parts.size()) {
                return;
            }
            telling = List.copyOf(parts.subList(told, parts.size()));
            told = parts.size();
        }
        for (Part part : telling) {
            sink.report(part.topic(), part.code(), part.message());
        }
    }
}