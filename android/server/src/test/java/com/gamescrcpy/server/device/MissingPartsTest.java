package com.gamescrcpy.server.device;

import static org.junit.jupiter.api.Assertions.assertEquals;

import com.gamescrcpy.protocol.Enums.ErrorCode;
import java.util.ArrayList;
import java.util.List;
import org.junit.jupiter.api.Test;

class MissingPartsTest {

    private record Told(ErrorCode code, String message) {
    }

    @Test
    void r11AMissingPartIsToldToTheComputerOnceWhenTheSessionOpens() {
        final List<Told> told = new ArrayList<>();
        final MissingParts parts = new MissingParts((code, message) -> told.add(new Told(code, message)));
        parts.add(ErrorCode.CHANNEL_UNAVAILABLE, "apps cannot be listed: no package manager", null);
        assertEquals(List.of(), told);
        parts.report();
        assertEquals(List.of(new Told(ErrorCode.CHANNEL_UNAVAILABLE, "apps cannot be listed: no package manager")),
                told);
        parts.report();
        assertEquals(1, told.size());
    }

    @Test
    void r11AReconnectedSessionIsToldAgainWhatIsStillMissing() {
        final List<Told> told = new ArrayList<>();
        final MissingParts parts = new MissingParts((code, message) -> told.add(new Told(code, message)));
        parts.add(ErrorCode.PERMISSION_DENIED, "the phone's settings cannot be read", null);
        parts.report();
        parts.beginSession();
        parts.report();
        assertEquals(2, told.size());
        assertEquals(told.get(0), told.get(1));
    }

    @Test
    void r11APartThatFailsLaterIsToldOnceAndThenOnlyAddedOnce() {
        final List<Told> told = new ArrayList<>();
        final MissingParts parts = new MissingParts((code, message) -> told.add(new Told(code, message)));
        parts.add(ErrorCode.CHANNEL_UNAVAILABLE, "the clipboard cannot be reached", null);
        parts.report();
        parts.add(ErrorCode.CHANNEL_UNAVAILABLE, "display 3 cannot be read", null);
        parts.report();
        assertEquals(2, told.size());
        assertEquals(new Told(ErrorCode.CHANNEL_UNAVAILABLE, "display 3 cannot be read"), told.get(1));
        parts.report();
        assertEquals(2, told.size());
    }
}