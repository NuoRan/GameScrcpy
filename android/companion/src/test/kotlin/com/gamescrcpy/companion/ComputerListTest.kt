package com.gamescrcpy.companion

import com.gamescrcpy.protocol.Enums.ComputerLink
import com.gamescrcpy.protocol.Messages
import org.junit.jupiter.api.Assertions.assertEquals
import org.junit.jupiter.api.Assertions.assertFalse
import org.junit.jupiter.api.Assertions.assertTrue
import org.junit.jupiter.api.DisplayName
import org.junit.jupiter.api.Test

class ComputerListTest {
    private class MemoryStore : SyncStore {
        val values = HashMap<String, String?>()

        override fun read(key: String): String? = values[key]

        override fun write(key: String, value: String?) {
            values[key] = value
        }
    }

    private fun idOf(id: Int) = Hex.encode(ByteArray(16) { id.toByte() })

    @Test
    @DisplayName("R12: the computers the phone connected to keep their name, their last connection and their address")
    fun r12AComputerKeepsItsNameTimeAndAddress() {
        val store = MemoryStore()
        var now = 1_000L
        val sync = SettingsSync(store) { now }
        val link = sync.open("urn:pc") { }
        val message = Messages.CompanionSettings().also {
            it.computer = ByteArray(16) { 7 }
            it.name = "DESKTOP-NUORAN"
            it.link = ComputerLink.LAN
        }
        sync.snapshot(link, message)
        sync.close(link)

        val pairing = Pairing("urn:pc", "ab".repeat(32), "192.168.1.20", 27185)
        val listed = ComputerList.entries(sync, listOf(pairing), connectedId = null)
        assertEquals(1, listed.size)
        val computer = listed.single()
        assertEquals(idOf(7), computer.id)
        assertEquals("DESKTOP-NUORAN", computer.name)
        assertEquals(1_000L, computer.lastSeen)
        assertEquals("192.168.1.20:27185", computer.address)
        assertEquals(ComputerLink.LAN, computer.link)
        assertTrue(computer.paired)
        assertFalse(computer.connected)
        assertTrue(ComputerList.connectable(computer))
    }

    @Test
    @DisplayName("R12: a computer only paired over Wi-Fi is listed, and the connected one cannot be connected again")
    fun r12PairedOnlyComputersAreListed() {
        val store = MemoryStore()
        val sync = SettingsSync(store) { 1_000L }
        val link = sync.open("") { }
        sync.snapshot(link, Messages.CompanionSettings().also { it.computer = ByteArray(16) { 1 } })

        val paired = Pairing("cd".repeat(16), "ef".repeat(32), "10.0.0.5", 27185)
        val listed = ComputerList.entries(sync, listOf(paired), connectedId = idOf(1))
        assertEquals(2, listed.size)
        assertFalse(ComputerList.connectable(listed[0]))
        assertTrue(listed[0].connected)
        assertEquals("10.0.0.5:27185", listed[1].address)
        assertEquals(ComputerLink.LAN, listed[1].link)
        assertTrue(ComputerList.connectable(listed[1]))
        assertFalse(ComputerList.connectable(listed[1].copy(paired = false)))
    }
}
