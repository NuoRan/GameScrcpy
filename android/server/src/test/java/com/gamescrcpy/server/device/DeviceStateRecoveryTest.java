package com.gamescrcpy.server.device;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertNull;

import com.gamescrcpy.server.wrappers.PlatformException;
import java.util.ArrayList;
import java.util.List;
import org.junit.jupiter.api.Test;

class DeviceStateRecoveryTest {

    private static final class FakeStore implements StayAwake.Store, ShowTouches.Store {
        String value;
        final List<String> writes = new ArrayList<>();

        FakeStore(String value) {
            this.value = value;
        }

        @Override
        public String get() throws PlatformException {
            return value;
        }

        @Override
        public void put(String newValue) throws PlatformException {
            writes.add(newValue);
            value = newValue;
        }
    }

    private static final class FakeJournal implements StayAwake.Journal, ShowTouches.Journal {
        final List<String> lines = new ArrayList<>();
        final List<List<String>> written = new ArrayList<>();
        boolean cleared;

        @Override
        public List<String> read() {
            return List.copyOf(lines);
        }

        @Override
        public void write(List<String> written) {
            lines.clear();
            lines.addAll(written);
            this.written.add(List.copyOf(written));
            cleared = false;
        }

        @Override
        public void clear() {
            lines.clear();
            cleared = true;
        }
    }

    @Test
    void r11ASessionKilledWhileThePhoneStaysAwakeGivesItItsOwnValueBack() throws PlatformException {
        final FakeStore store = new FakeStore(StayAwake.PLUGGED_IN);
        final FakeJournal journal = new FakeJournal();
        journal.lines.add("1");
        journal.lines.add(StayAwake.PLUGGED_IN);

        final StayAwake awake = new StayAwake(store, journal);

        assertEquals("1", store.value);
        assertEquals(List.of("1"), store.writes);
        assertNull(awake.restore());
        assertEquals(List.of("1"), store.writes, "the recovered value must not be written a second time");
    }

    @Test
    void r11ASessionKilledWhileTouchesAreShownGivesTheDisplayBack() throws PlatformException {
        final FakeStore store = new FakeStore("1");
        final FakeJournal journal = new FakeJournal();
        journal.lines.add("");
        journal.lines.add("1");

        final ShowTouches touches = new ShowTouches(store, journal);

        assertEquals("0", store.value);
        assertEquals(List.of("0"), store.writes);
        assertNull(touches.restore());
    }

    @Test
    void r11ARecordThatNoLongerMatchesTheSettingIsDroppedWithoutTouchingThePhone() throws PlatformException {
        final FakeStore store = new FakeStore("3");
        final FakeJournal journal = new FakeJournal();
        journal.lines.add("1");
        journal.lines.add(StayAwake.PLUGGED_IN);

        new StayAwake(store, journal);

        assertEquals("3", store.value);
        assertEquals(List.of(), store.writes);
        assertNull(new StayAwake(store, journal).restore());
    }

    @Test
    void r11ASettingThatIsPutBackWhileTheSessionEndsIsRecordedUntilTheEnd() throws PlatformException {
        final FakeStore store = new FakeStore("1");
        final FakeJournal journal = new FakeJournal();
        final StayAwake awake = new StayAwake(store, journal);

        awake.set(true);
        assertEquals(List.of("1", StayAwake.PLUGGED_IN), journal.written.get(0));
        awake.restore();
        assertEquals(List.of(), journal.lines);

        awake.set(true);
        assertEquals(List.of("1", StayAwake.PLUGGED_IN), journal.written.get(1));
        assertEquals("1", store.value);
    }
}