package com.gamescrcpy.companion

enum class PermissionId { OVERLAY, INPUT_METHOD, NOTIFICATIONS }

data class PermissionEntry(val id: PermissionId, val allowed: Boolean)

object PermissionList {
    fun entries(overlay: Boolean, inputMethod: Boolean, notifications: Boolean): List<PermissionEntry> = listOf(
        PermissionEntry(PermissionId.OVERLAY, overlay),
        PermissionEntry(PermissionId.INPUT_METHOD, inputMethod),
        PermissionEntry(PermissionId.NOTIFICATIONS, notifications),
    )

    fun missing(entries: List<PermissionEntry>): List<PermissionId> =
        entries.filter { !it.allowed }.map { it.id }
}
