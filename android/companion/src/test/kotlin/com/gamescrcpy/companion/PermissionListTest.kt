package com.gamescrcpy.companion

import org.junit.jupiter.api.Assertions.assertEquals
import org.junit.jupiter.api.Assertions.assertFalse
import org.junit.jupiter.api.Assertions.assertTrue
import org.junit.jupiter.api.DisplayName
import org.junit.jupiter.api.Test

class PermissionListTest {
    @Test
    @DisplayName("R12: the permission list carries the overlay, the input method and the notifications and says which are missing")
    fun r12ThePermissionListSaysWhatIsMissing() {
        val all = PermissionList.entries(overlay = true, inputMethod = true, notifications = true)
        assertEquals(listOf(PermissionId.OVERLAY, PermissionId.INPUT_METHOD, PermissionId.NOTIFICATIONS),
            all.map { it.id })
        assertTrue(all.all { it.allowed })
        assertTrue(PermissionList.missing(all).isEmpty())

        val some = PermissionList.entries(overlay = true, inputMethod = false, notifications = false)
        assertEquals(listOf(PermissionId.INPUT_METHOD, PermissionId.NOTIFICATIONS), PermissionList.missing(some))
        assertFalse(some[1].allowed)
        assertTrue(some[0].allowed)
    }
}
