package com.gamescrcpy.server.wrappers;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertNotNull;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.util.ArrayList;
import java.util.List;
import org.junit.jupiter.api.Test;

class DisplayPowerTest {

    private static final class Screen implements DisplayPower.Screen {
        final String name;
        final List<String> calls;
        final boolean refuses;

        Screen(List<String> calls, String name, boolean refuses) {
            this.calls = calls;
            this.name = name;
            this.refuses = refuses;
        }

        @Override
        public String name() {
            return name;
        }

        @Override
        public void setPowerMode(boolean on) throws ReflectiveOperationException {
            calls.add(name + (on ? " on" : " off"));
            if (refuses) {
                throw new NoSuchMethodException("the phone refused " + name);
            }
        }
    }

    @Test
    void r10ADisplayThatRefusesTheModeFallsBackToTheBuiltInOneAndTheOthersStillSwitch() throws Exception {
        final List<String> calls = new ArrayList<>();
        final DisplayPower power = new DisplayPower(
                () -> List.of(new Screen(calls, "display 1", true), new Screen(calls, "display 2", false)),
                new Screen(calls, "the built-in display", false));
        power.set(false);
        assertEquals(List.of("display 1 off", "the built-in display off", "display 2 off"), calls);
    }

    @Test
    void r10TheBuiltInDisplayIsSwitchedWhenNoPhysicalDisplayCanBeListed() throws Exception {
        final List<String> calls = new ArrayList<>();
        final DisplayPower power = new DisplayPower(List::of, new Screen(calls, "the built-in display", false));
        power.set(true);
        assertEquals(List.of("the built-in display on"), calls);
    }

    @Test
    void r10AScreenThatCouldNotBeSwitchedAnywhereIsReportedAsSuch() {
        final List<String> calls = new ArrayList<>();
        final DisplayPower power = new DisplayPower(() -> List.of(new Screen(calls, "display 1", true)), null);
        final PlatformException failure = assertThrows(PlatformException.class, () -> power.set(false));
        assertTrue(failure.getMessage().contains("off"));
        assertNotNull(failure.getCause());
        assertEquals(List.of("display 1 off"), calls);
    }
}
