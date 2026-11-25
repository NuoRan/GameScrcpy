package com.gamescrcpy.companion

import com.gamescrcpy.protocol.Enums.CompanionItem
import com.gamescrcpy.protocol.Enums.CursorSize as WireCursorSize
import com.gamescrcpy.protocol.Enums.CursorStyle as WireCursorStyle
import com.gamescrcpy.protocol.Enums.HintBar as WireHintBar
import com.gamescrcpy.protocol.Messages
import org.junit.jupiter.api.Assertions.assertEquals
import org.junit.jupiter.api.DisplayName
import org.junit.jupiter.api.Test

class PhoneOptionsTest {
    private class MemoryStore : SyncStore {
        val values = HashMap<String, String?>()

        override fun read(key: String): String? = values[key]

        override fun write(key: String, value: String?) {
            values[key] = value
        }
    }

    private fun options(store: MemoryStore) = PhoneOptions.wrap(SettingsSync(store) { 1_000L }, store)

    @Test
    @DisplayName("R12: the phone's own options start at the current look and survive a restart")
    fun optionsStartAtTheCurrentLookAndSurvive() {
        val store = MemoryStore()
        val options = options(store)
        assertEquals(CursorSize.MEDIUM, options.cursorSize)
        assertEquals(CursorStyle.ARROW, options.cursorStyle)
        assertEquals(ImeBar.BOTTOM, options.imeBar)
        assertEquals(1.25f, CursorSize.MEDIUM.scale)

        var heard = 0
        options.addListener { heard++ }
        options.chooseCursorSize(CursorSize.LARGE)
        options.chooseCursorSize(CursorSize.LARGE)
        options.chooseCursorStyle(CursorStyle.DOT)
        options.chooseImeBar(ImeBar.TOP)
        assertEquals(3, heard)

        val again = options(store)
        assertEquals(CursorSize.LARGE, again.cursorSize)
        assertEquals(CursorStyle.DOT, again.cursorStyle)
        assertEquals(ImeBar.TOP, again.imeBar)
    }

    @Test
    @DisplayName("R12: unknown stored options fall back to the defaults")
    fun unknownStoredOptionsFallBack() {
        val store = MemoryStore()
        store.values["cursorSize"] = "huge"
        store.values["cursorStyle"] = ""
        store.values["imeBar"] = "left"
        val options = options(store)
        assertEquals(CursorSize.MEDIUM, options.cursorSize)
        assertEquals(CursorStyle.ARROW, options.cursorStyle)
        assertEquals(ImeBar.BOTTOM, options.imeBar)
    }

    @Test
    @DisplayName("R12: the options stored by the previous version move into the synced settings and are cleared")
    fun previousOptionsMoveIntoTheSync() {
        val store = MemoryStore()
        store.values["cursorSize"] = "large"
        store.values["cursorStyle"] = "dot"
        store.values["imeBar"] = "top"
        val sync = SettingsSync(store) { 1_000L }
        val options = PhoneOptions.wrap(sync, store)
        assertEquals(CursorSize.LARGE, options.cursorSize)
        assertEquals(CursorStyle.DOT, options.cursorStyle)
        assertEquals(ImeBar.TOP, options.imeBar)
        assertEquals(null, store.values["cursorSize"])
        assertEquals(null, store.values["cursorStyle"])
        assertEquals(null, store.values["imeBar"])
        assertEquals(SyncValues(cursorSize = CursorSize.LARGE, cursorStyle = CursorStyle.DOT, hintBar = ImeBar.TOP),
            sync.values)
    }

    @Test
    @DisplayName("R12: a computer's snapshot sets the look, and the listener hears only when the look changes")
    fun theSnapshotSetsTheLook() {
        val store = MemoryStore()
        val sync = SettingsSync(store) { 1_000L }
        val options = PhoneOptions.wrap(sync, store)
        var heard = 0
        options.addListener { heard++ }
        val link = sync.open("") { }
        val message = Messages.CompanionSettings().also {
            it.computer = ByteArray(16) { 1 }
            it.cursorSize = WireCursorSize.LARGE
            it.cursorStyle = WireCursorStyle.DOT
            it.hintBar = WireHintBar.TOP
        }
        sync.snapshot(link, message)
        assertEquals(CursorSize.LARGE, options.cursorSize)
        assertEquals(CursorStyle.DOT, options.cursorStyle)
        assertEquals(ImeBar.TOP, options.imeBar)
        assertEquals(1, heard)
        sync.change(CompanionItem.IME, 0)
        assertEquals(1, heard)
    }
}