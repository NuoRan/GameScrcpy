package com.gamescrcpy.server.video;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

import org.junit.jupiter.api.Test;

class ParameterFailuresTest {

    @Test
    void r10EachParameterIsWarnedAboutOncePerSession() {
        final ParameterFailures failures = new ParameterFailures();
        assertTrue(failures.first(ParameterFailures.Parameter.BIT_RATE));
        assertFalse(failures.first(ParameterFailures.Parameter.BIT_RATE));
        assertTrue(failures.first(ParameterFailures.Parameter.KEY_FRAME));
        assertFalse(failures.first(ParameterFailures.Parameter.KEY_FRAME));
        assertTrue(failures.first(ParameterFailures.Parameter.PAUSE));
        assertFalse(failures.first(ParameterFailures.Parameter.PAUSE));
        assertEquals("a bit rate change", ParameterFailures.Parameter.BIT_RATE.description());
        assertEquals("a key frame request", ParameterFailures.Parameter.KEY_FRAME.description());
    }
}
