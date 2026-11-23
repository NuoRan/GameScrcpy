package com.gamescrcpy.server.device;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertNotNull;
import static org.junit.jupiter.api.Assertions.assertNull;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.junit.jupiter.api.Assertions.assertTrue;

import com.gamescrcpy.server.wrappers.PlatformException;
import java.util.ArrayList;
import java.util.List;
import org.junit.jupiter.api.Test;

class StayAwakeTest {

    private static final class FakeStore implements StayAwake.Store {
        String value;
        boolean refuseReads;
        boolean refuseWrites;
        final List<String> writes = new ArrayList<>();

        FakeStore(String value) {
            this.value = value;
        }

        @Override
        public String get() throws PlatformException {
            if (refuseReads) {
                throw new PlatformException("refused");
            }
            return value;
        }

        @Override
        public void put(String newValue) throws PlatformException {
            if (refuseWrites) {
                throw new PlatformException("refused");
            }
            writes.add(newValue);
            value = newValue;
        }
    }

    @Test
    void r10TheSessionEndGivesThePhoneItsOriginalScreenSleepBack() throws PlatformException {
        final FakeStore store = new FakeStore("1");
        final StayAwake awake = new StayAwake(store);
        awake.set(true);
        assertEquals("7", store.value);
        awake.set(true);
        awake.restore();
        assertEquals("1", store.value);
        assertEquals(List.of("7", "7", "1"), store.writes);
        awake.restore();
        assertEquals(List.of("7", "7", "1"), store.writes);
    }

    @Test
    void r10APhoneThatAlreadyStaysAwakeKeepsItsValue() throws PlatformException {
        final FakeStore store = new FakeStore("7");
        final StayAwake awake = new StayAwake(store);
        awake.set(true);
        awake.set(false);
        assertEquals("7", store.value);
    }

    @Test
    void r10AnUnsetSettingIsGivenBackAsOff() throws PlatformException {
        final FakeStore store = new FakeStore(null);
        final StayAwake awake = new StayAwake(store);
        awake.set(true);
        awake.restore();
        assertEquals("0", store.value);
    }

    @Test
    void r10AnUnreadableSettingIsNotChanged() {
        final FakeStore store = new FakeStore("0");
        store.refuseReads = true;
        final StayAwake awake = new StayAwake(store);
        assertThrows(PlatformException.class, () -> awake.set(true));
        awake.restore();
        assertEquals(List.of(), store.writes);
    }

    @Test
    void r11ARefusedRestoreSaysWhyItFailed() throws PlatformException {
        final FakeStore store = new FakeStore("0");
        final StayAwake awake = new StayAwake(store);
        awake.set(true);
        store.refuseWrites = true;
        final String problem = awake.restore();
        assertNotNull(problem);
        assertTrue(problem.contains("screen-sleep"));
        assertEquals(List.of("7"), store.writes);
    }

    @Test
    void r11ARestoreThatWorksReportsNothing() throws PlatformException {
        final FakeStore store = new FakeStore("0");
        final StayAwake awake = new StayAwake(store);
        awake.set(true);
        assertNull(awake.restore());
        assertNull(awake.restore());
    }
}
