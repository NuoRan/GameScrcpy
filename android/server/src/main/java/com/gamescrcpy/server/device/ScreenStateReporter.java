package com.gamescrcpy.server.device;

import com.gamescrcpy.protocol.Messages.ScreenState;
import com.gamescrcpy.server.Log;
import com.gamescrcpy.server.wrappers.PlatformException;
import java.util.function.BooleanSupplier;

public final class ScreenStateReporter implements AutoCloseable {

    public interface Platform extends AutoCloseable {
        boolean interactive();

        void watch(Runnable onChange) throws PlatformException;

        @Override
        void close();
    }

    public interface Sink {
        void send(ScreenState state);
    }

    private final Platform platform;
    private final BooleanSupplier displayOffByClient;
    private final Runnable systemOwnsScreen;
    private final Sink sink;
    private boolean watching;
    private int lastFlags = -1;
    private boolean warned;

    public ScreenStateReporter(Platform platform, BooleanSupplier displayOffByClient, Runnable systemOwnsScreen,
                               Sink sink) {
        this.platform = platform;
        this.displayOffByClient = displayOffByClient;
        this.systemOwnsScreen = systemOwnsScreen;
        this.sink = sink;
    }

    public synchronized void start() throws PlatformException {
        if (!watching) {
            platform.watch(this::changed);
            watching = true;
        }
        send();
    }

    public synchronized void send() {
        send(sample());
    }

    public synchronized void changed() {
        try {
            final ScreenState state = sample();
            if (state.flags != lastFlags) {
                send(state);
            }
        } catch (RuntimeException e) {
            warn(e);
        }
    }

    ScreenState sample() {
        final ScreenState state = new ScreenState();
        int flags = 0;
        final boolean interactive = platform.interactive();
        if (!interactive) {
            systemOwnsScreen.run();
        }
        if (interactive) {
            flags |= ScreenState.AWAKE;
        }
        if (displayOffByClient.getAsBoolean()) {
            flags |= ScreenState.DISPLAY_OFF;
        }
        state.flags = flags;
        return state;
    }

    @Override
    public synchronized void close() {
        if (!watching) {
            return;
        }
        watching = false;
        platform.close();
    }

    private void send(ScreenState state) {
        lastFlags = state.flags;
        sink.send(state);
    }

    private void warn(RuntimeException cause) {
        if (warned) {
            return;
        }
        warned = true;
        Log.w("cannot report the phone's screen state", cause);
    }
}
