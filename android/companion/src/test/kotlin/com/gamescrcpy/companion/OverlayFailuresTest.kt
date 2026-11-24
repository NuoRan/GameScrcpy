package com.gamescrcpy.companion

import com.gamescrcpy.protocol.Constants
import com.gamescrcpy.protocol.Enums.OverlayStatus
import org.junit.jupiter.api.Assertions.assertEquals
import org.junit.jupiter.api.Assertions.assertTrue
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
        assertEquals("IllegalArgumentException", errorText(IllegalArgumentException()))
    }

    @Test
    fun r11AMissingPermissionAndAWindowThatCannotBeAddedAreDifferentStatuses() {
        assertEquals(OverlayStatus.NO_PERMISSION, OverlayFailures.statusOf(null))
        assertEquals(OverlayStatus.NO_PERMISSION, OverlayFailures.statusOf(OverlayFailure.PermissionDenied))
        assertEquals(OverlayStatus.FAILED,
            OverlayFailures.statusOf(OverlayFailure.Failed("IllegalStateException: the window cannot be added")))
        assertEquals("", OverlayFailures.problemOf(null))
        assertEquals("", OverlayFailures.problemOf(OverlayFailure.PermissionDenied))
        assertEquals("IllegalStateException: the window cannot be added",
            OverlayFailures.problemOf(OverlayFailure.Failed("IllegalStateException: the window cannot be added")))
    }

    @Test
    fun r11AProblemThatIsTooLongIsCutToWhatTheMessageCanCarry() {
        val long = "x".repeat(Constants.MAX_OVERLAY_PROBLEM * 2)
        assertEquals("x".repeat(Constants.MAX_OVERLAY_PROBLEM), OverlayFailures.problemOf(OverlayFailure.Failed(long)))
        val wide = OverlayFailures.problemOf(OverlayFailure.Failed("字".repeat(Constants.MAX_OVERLAY_PROBLEM)))
        assertEquals("字".repeat(Constants.MAX_OVERLAY_PROBLEM / 3), wide)
        assertTrue(wide.toByteArray(Charsets.UTF_8).size <= Constants.MAX_OVERLAY_PROBLEM)
    }
}
