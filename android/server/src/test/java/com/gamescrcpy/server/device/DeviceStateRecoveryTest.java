package com.gamescrcpy.server.device;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.junit.jupiter.api.Assertions.assertTrue;

import com.gamescrcpy.server.wrappers.PlatformException;
import java.util.ArrayList;
import java.util.List;
import org.junit.jupiter.api.Test;

class DeviceStateRecoveryTest {

    private static final class FakeStore implements StayAwake.Store, ShowTouches.Store {
        String value;
        final List<String> writes = new ArrayList<>();
        final List<List<String>> recordedAtWrite = new ArrayList<>();
        FakeJournal journal;
        boolean refuses;

        FakeStore(String value) {
            this.value = value;
        }

        @Override
        public String get() throws PlatformException {
            return value;
        }

        @Override
        public void put(String newValue) throws PlatformException {
            if (refuses) {
                throw new PlatformException("the setting is refused");
            }
            if (journal != null) {
                recordedAtWrite.add(journal.read());
            }
            writes.add(newValue);
            value = newValue;
        }
    }

    private static final class FakeJournal implements Journal {
        final List<String> lines = new ArrayList<>();
        final List<List<String>> written = new ArrayList<>();

        @Override
        public List<String> read() {
            return List.copyOf(lines);
        }

        @Override
        public void write(List<String> written) {
            lines.clear();
            lines.addAll(written);
            this.written.add(List.copyOf(written));
        }

        @Override
        public void clear() {
            lines.clear();
        }
    }

    private static final class FakeLock implements OrientationLock.Lock {
        final List<String> actions = new ArrayList<>();
        boolean frozen;
        int rotation = 2;
        boolean refuses;

        @Override
        public boolean isFrozen(int displayId) {
            return frozen;
        }

        @Override
        public int rotation(int displayId) {
            return rotation;
        }

        @Override
        public void freeze(int displayId, int rotation) throws PlatformException {
            if (refuses) {
                throw new PlatformException("the rotation cannot be locked");
            }
            actions.add("freeze " + displayId + " " + rotation);
            frozen = true;
            this.rotation = rotation;
        }

        @Override
        public void thaw(int displayId) throws PlatformException {
            if (refuses) {
                throw new PlatformException("the rotation cannot be unlocked");
            }
            actions.add("thaw " + displayId);
            frozen = false;
        }
    }

    private static final class FakePower implements ScreenPower.Power {
        final List<Boolean> set = new ArrayList<>();
        boolean refuses;

        @Override
        public void set(boolean on) throws PlatformException {
            if (refuses) {
                throw new PlatformException("the screen power cannot be changed");
            }
            set.add(on);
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
        assertTrue(journal.lines.isEmpty());
        assertEquals(null, awake.restore());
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
        assertTrue(journal.lines.isEmpty());
        assertEquals(null, touches.restore());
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
        assertTrue(journal.lines.isEmpty());
    }

    @Test
    void r11ASettingThatIsChangedIsRecordedUntilItIsGivenBack() throws PlatformException {
        final FakeStore store = new FakeStore("1");
        final FakeJournal journal = new FakeJournal();
        final StayAwake awake = new StayAwake(store, journal);

        awake.set(true);
        assertEquals(List.of("1", StayAwake.PLUGGED_IN), journal.written.get(0));
        awake.restore();
        assertTrue(journal.lines.isEmpty());

        awake.set(true);
        assertEquals(List.of("1", StayAwake.PLUGGED_IN), journal.written.get(1));
        assertEquals(StayAwake.PLUGGED_IN, store.value);
    }

    @Test
    void r11AShowTouchesRecordIsWrittenWhileTheTouchesAreShown() throws PlatformException {
        final FakeStore store = new FakeStore("0");
        final FakeJournal journal = new FakeJournal();
        final ShowTouches touches = new ShowTouches(store, journal);

        touches.set(true);
        assertEquals(List.of("0", "1"), journal.written.get(0));
        touches.restore();
        assertTrue(journal.lines.isEmpty());
    }

    @Test
    void r11ARotationFrozenByASessionThatWasKilledIsThawedAgain() {
        final FakeJournal journal = new FakeJournal();
        journal.lines.add("0");
        journal.lines.add("2");
        final FakeLock lock = new FakeLock();
        lock.frozen = true;

        new OrientationLock(lock, journal);

        assertEquals(List.of("thaw 0"), lock.actions);
        assertTrue(journal.lines.isEmpty());
    }

    @Test
    void r11ARotationThatWasFrozenBeforeTheSessionIsFrozenAtTheSameAngleAgain() {
        final FakeJournal journal = new FakeJournal();
        journal.lines.add("1");
        journal.lines.add("3");
        final FakeLock lock = new FakeLock();
        lock.frozen = true;

        new OrientationLock(lock, journal);

        assertEquals(List.of("freeze 0 3"), lock.actions);
        assertTrue(journal.lines.isEmpty());
    }

    @Test
    void r11ALockedRotationIsRecordedAndGivenBackOnRestore() throws PlatformException {
        final FakeJournal journal = new FakeJournal();
        final FakeLock lock = new FakeLock();
        final OrientationLock orientation = new OrientationLock(lock, journal);

        orientation.set(2);
        assertEquals(List.of("0", "2"), journal.written.get(0));
        orientation.restore();
        assertEquals(List.of("freeze 0 1", "thaw 0"), lock.actions);
        assertTrue(journal.lines.isEmpty());
    }

    @Test
    void r11AScreenLeftOffByASessionThatWasKilledIsTurnedOnAgain() {
        final FakeJournal journal = new FakeJournal();
        journal.lines.add("off");
        final FakePower power = new FakePower();

        new ScreenPower(power, journal);

        assertEquals(List.of(true), power.set);
        assertTrue(journal.lines.isEmpty());
    }

    @Test
    void r11AScreenThatWasNeverTurnedOffIsNotTouched() {
        final FakeJournal journal = new FakeJournal();
        final FakePower power = new FakePower();

        new ScreenPower(power, journal);

        assertEquals(List.of(), power.set);
    }

    @Test
    void r11TurningTheScreenOffIsRecordedAndGivingItBackForgetsIt() throws PlatformException {
        final FakeJournal journal = new FakeJournal();
        final FakePower power = new FakePower();
        final ScreenPower screen = new ScreenPower(power, journal);

        screen.set(false);
        assertEquals(List.of("off"), journal.read());
        screen.restore();
        assertEquals(List.of(false, true), power.set);
        assertTrue(journal.read().isEmpty());
    }

    @Test
    void r11ARotationThatAlreadyFollowsThePhoneAgainIsLeftAloneAndItsRecordDropped() {
        final FakeJournal journal = new FakeJournal();
        journal.lines.add("0");
        journal.lines.add("2");
        final FakeLock lock = new FakeLock();

        new OrientationLock(lock, journal);

        assertEquals(List.of(), lock.actions);
        assertTrue(journal.lines.isEmpty());
    }

    @Test
    void r11TheRecordIsWrittenBeforeThePhonesSettingChanges() throws PlatformException {
        final FakeStore store = new FakeStore("1");
        final FakeJournal journal = new FakeJournal();
        store.journal = journal;
        final StayAwake awake = new StayAwake(store, journal);

        awake.set(true);

        assertEquals(List.of(List.of("1", StayAwake.PLUGGED_IN)), store.recordedAtWrite);
    }

    @Test
    void r11ASettingThePhoneRefusesLeavesNoRecord() {
        final FakeStore store = new FakeStore("0");
        store.refuses = true;
        final FakeJournal journal = new FakeJournal();
        final ShowTouches touches = new ShowTouches(store, journal);

        assertThrows(PlatformException.class, () -> touches.set(true));
        assertTrue(journal.lines.isEmpty());

        final FakeLock lock = new FakeLock();
        lock.refuses = true;
        final OrientationLock orientation = new OrientationLock(lock, journal);
        assertThrows(PlatformException.class, () -> orientation.set(2));
        assertTrue(journal.lines.isEmpty());

        final FakePower power = new FakePower();
        power.refuses = true;
        final ScreenPower screen = new ScreenPower(power, journal);
        assertThrows(PlatformException.class, () -> screen.set(false));
        assertTrue(journal.lines.isEmpty());
    }

    @Test
    void r11ARotationOrScreenThatCannotBeGivenBackKeepsItsRecordForTheNextStart() throws PlatformException {
        final FakeJournal rotationJournal = new FakeJournal();
        final FakeLock lock = new FakeLock();
        final OrientationLock orientation = new OrientationLock(lock, rotationJournal);
        orientation.set(2);
        lock.refuses = true;
        orientation.restore();
        assertEquals(List.of("0", "2"), rotationJournal.read());

        final FakeJournal screenJournal = new FakeJournal();
        final FakePower power = new FakePower();
        final ScreenPower screen = new ScreenPower(power, screenJournal);
        screen.set(false);
        power.refuses = true;
        screen.restore();
        assertEquals(List.of("off"), screenJournal.read());
    }
}
