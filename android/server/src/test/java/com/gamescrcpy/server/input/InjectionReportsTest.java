package com.gamescrcpy.server.input;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.atomic.AtomicLong;
import org.junit.jupiter.api.Test;

class InjectionReportsTest {

    @Test
    void r10RefusedInputIsReportedOnceEveryTenSecondsWithItsCount() {
        final List<String> messages = new ArrayList<>();
        final AtomicLong now = new AtomicLong(1_000);
        final InjectionReports reports = new InjectionReports(messages::add, now::get);
        assertTrue(reports.check(true));
        assertTrue(messages.isEmpty());

        assertFalse(reports.check(false));
        assertEquals(List.of("the phone refused 1 input event"), messages);

        reports.check(false);
        reports.check(false);
        assertEquals(1, messages.size());

        now.addAndGet(InjectionReports.INTERVAL_MS - 1);
        reports.check(false);
        assertEquals(1, messages.size());

        now.addAndGet(1);
        reports.check(false);
        assertEquals(2, messages.size());
        assertEquals("the phone refused 4 input events", messages.get(1));
    }
}
