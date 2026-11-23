package com.gamescrcpy.companion

import org.junit.jupiter.api.Assertions.assertEquals
import org.junit.jupiter.api.Test

class OverlayFailuresTest {

    @Test
    fun r10AMissingPermissionIsToldApartFromAWindowThatCannotBeAdded() {
        assertEquals(
            OverlayFailure.PermissionDenied,
            OverlayFailures.of(granted = false, error = IllegalStateException("the window cannot be added")),
        )
        assertEquals(
            OverlayFailure.PermissionDenied,
            OverlayFailures.of(granted = true, error = SecurityException("no overlay permission")),
        )
        assertEquals(
            OverlayFailure.Failed("IllegalStateException: the window cannot be added"),
            OverlayFailures.of(granted = true, error = IllegalStateException("the window cannot be added")),
        )
    }

    @Test
    fun r10AFailureWithoutAMessageStillNamesTheExceptionClass() {
        assertEquals(
            OverlayFailure.Failed("IllegalArgumentException"),
            OverlayFailures.of(granted = true, error = IllegalArgumentException()),
        )
        assertEquals("IllegalArgumentException", OverlayFailures.describe(IllegalArgumentException()))
    }
}
