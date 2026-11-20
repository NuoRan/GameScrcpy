package com.gamescrcpy.server.device;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

import com.gamescrcpy.protocol.Messages.ScreenState;
import com.gamescrcpy.server.wrappers.PlatformException;
import java.util.ArrayList;
import java.util.List;
import org.junit.jupiter.api.Test;

class ScreenStateReporterTest {

    private static final class FakePlatform implements ScreenStateReporter.Platform {
        boolean interactive = true;
        Runnable onChange;
        int watches;
        int closes;

        @Override
        public boolean interactive() {
            return interactive;
        }

        @Override
        public void watch(Runnable callback) throws PlatformException {
            ++watches;
            onChange = callback;
        }

        @Override
        public void close() {
            ++closes;
        }
    }

    private static final class RecordingSink implements ScreenStateReporter.Sink {
        final List<ScreenState> states = new ArrayList<>();

        @Override
        public void send(ScreenState state) {
            states.add(state);
        }

        int last() {
            return states.isEmpty() ? -1 : states.get(states.size() - 1).flags;
        }
    }

    private static Runnable forgetClientOff(boolean[] clientOff, int[] forgot) {
        return () -> {
            ++forgot[0];
            clientOff[0] = false;
        };
    }

    @Test
    void awakeWithTheClientScreenOffIsReportedOffAndSleepingForgetsIt() {
        final FakePlatform platform = new FakePlatform();
        final boolean[] clientOff = {true};
        final int[] forgot = {0};
        final RecordingSink sink = new RecordingSink();
        final ScreenStateReporter reporter = new ScreenStateReporter(platform, () -> clientOff[0],
                forgetClientOff(clientOff, forgot), sink);

        assertEquals(ScreenState.AWAKE | ScreenState.DISPLAY_OFF, reporter.sample().flags);
        assertEquals(0, forgot[0]);

        platform.interactive = false;
        assertEquals(0, reporter.sample().flags);
        assertEquals(1, forgot[0]);
        assertFalse(clientOff[0]);

        platform.interactive = true;
        assertEquals(ScreenState.AWAKE, reporter.sample().flags);
    }

    @Test
    void startingWatchesTheDisplaysAndSendsTheStateOnce() throws PlatformException {
        final FakePlatform platform = new FakePlatform();
        final RecordingSink sink = new RecordingSink();
        final ScreenStateReporter reporter = new ScreenStateReporter(platform, () -> false, () -> { }, sink);

        reporter.start();
        assertEquals(1, platform.watches);
        assertEquals(List.of(ScreenState.AWAKE), sink.states.stream().map(state -> state.flags).toList());

        reporter.changed();
        assertEquals(1, sink.states.size());
    }

    @Test
    void aClientChangeIsReportedThroughChanged() throws PlatformException {
        final FakePlatform platform = new FakePlatform();
        final boolean[] clientOff = {false};
        final int[] forgot = {0};
        final RecordingSink sink = new RecordingSink();
        final ScreenStateReporter reporter = new ScreenStateReporter(platform, () -> clientOff[0],
                forgetClientOff(clientOff, forgot), sink);

        reporter.start();
        assertEquals(List.of(ScreenState.AWAKE), sink.states.stream().map(state -> state.flags).toList());

        clientOff[0] = true;
        reporter.changed();
        assertEquals(ScreenState.AWAKE | ScreenState.DISPLAY_OFF, sink.last());
        assertEquals(2, sink.states.size());

        clientOff[0] = false;
        reporter.changed();
        assertEquals(ScreenState.AWAKE, sink.last());
        assertEquals(3, sink.states.size());
    }

    @Test
    void everyChangeIsSentOnceAndRepeatsAreNot() throws PlatformException {
        final FakePlatform platform = new FakePlatform();
        final boolean[] clientOff = {false};
        final int[] forgot = {0};
        final RecordingSink sink = new RecordingSink();
        final ScreenStateReporter reporter = new ScreenStateReporter(platform, () -> clientOff[0],
                forgetClientOff(clientOff, forgot), sink);
        reporter.start();
        assertTrue(platform.onChange != null);

        platform.interactive = false;
        platform.onChange.run();
        assertEquals(0, sink.last());
        assertEquals(2, sink.states.size());

        platform.onChange.run();
        assertEquals(2, sink.states.size());

        platform.interactive = true;
        clientOff[0] = true;
        platform.onChange.run();
        assertEquals(ScreenState.AWAKE | ScreenState.DISPLAY_OFF, sink.last());

        clientOff[0] = false;
        platform.onChange.run();
        assertEquals(ScreenState.AWAKE, sink.last());

        reporter.send();
        assertEquals(5, sink.states.size());
        assertEquals(ScreenState.AWAKE, sink.last());
    }

    @Test
    void theDisplayListenerIsGivenBackOnce() throws PlatformException {
        final FakePlatform platform = new FakePlatform();
        final ScreenStateReporter reporter = new ScreenStateReporter(platform, () -> false, () -> { },
                new RecordingSink());
        reporter.close();
        assertEquals(0, platform.closes);

        reporter.start();
        reporter.close();
        reporter.close();
        assertEquals(1, platform.closes);
    }
}
