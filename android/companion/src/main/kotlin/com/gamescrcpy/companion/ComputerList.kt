package com.gamescrcpy.companion

import com.gamescrcpy.protocol.Enums.ComputerLink

data class ComputerEntry(
    val id: String,
    val pc: String,
    val name: String,
    val lastSeen: Long,
    val address: String,
    val link: ComputerLink?,
    val paired: Boolean,
    val connected: Boolean,
)

object ComputerList {
    fun entries(sync: SettingsSync, pairings: List<Pairing>, connectedId: String?): List<ComputerEntry> {
        val known = sync.known
        val remembered = known.map { computer ->
            val pairing = pairings.firstOrNull { it.pc.isNotEmpty() && it.pc == computer.pc }
            ComputerEntry(
                id = computer.id,
                pc = computer.pc,
                name = computer.name,
                lastSeen = computer.lastSeen,
                address = pairing?.let { "${it.host}:${it.port}" }.orEmpty(),
                link = computer.link,
                paired = pairing != null,
                connected = computer.id == connectedId,
            )
        }
        val pairedOnly = pairings.filter { pairing -> known.none { it.pc == pairing.pc } }.map { pairing ->
            ComputerEntry(
                id = "",
                pc = pairing.pc,
                name = "",
                lastSeen = 0,
                address = "${pairing.host}:${pairing.port}",
                link = ComputerLink.LAN,
                paired = true,
                connected = false,
            )
        }
        return remembered + pairedOnly
    }

    fun connectable(entry: ComputerEntry): Boolean = entry.paired && !entry.connected
}
