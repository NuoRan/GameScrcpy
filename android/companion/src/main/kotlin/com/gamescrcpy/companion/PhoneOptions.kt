package com.gamescrcpy.companion

import android.content.Context
import com.gamescrcpy.protocol.Enums.CompanionItem
import java.util.concurrent.CopyOnWriteArrayList

enum class CursorSize(val key: String, val wire: Int, val scale: Float) {
    SMALL("small", 0, 1f),
    MEDIUM("medium", 1, 1.25f),
    LARGE("large", 2, 1.6f),
    ;

    companion object {
        fun of(wire: Int): CursorSize = entries.firstOrNull { it.wire == wire } ?: MEDIUM
    }
}

enum class CursorStyle(val key: String, val wire: Int) {
    ARROW("arrow", 0),
    DOT("dot", 1),
    ;

    companion object {
        fun of(wire: Int): CursorStyle = entries.firstOrNull { it.wire == wire } ?: ARROW
    }
}

enum class ImeBar(val key: String, val wire: Int) {
    BOTTOM("bottom", 0),
    TOP("top", 1),
    ;

    companion object {
        fun of(wire: Int): ImeBar = entries.firstOrNull { it.wire == wire } ?: BOTTOM
    }
}

class PhoneOptions private constructor(private val sync: SettingsSync, private val legacy: SyncStore) {
    fun interface Listener {
        fun changed()
    }

    private val listeners = CopyOnWriteArrayList<Listener>()
    private var shown = Shown(cursorSize = sync.values.cursorSize, cursorStyle = sync.values.cursorStyle,
        imeBar = sync.values.hintBar)
    private val watcher = SettingsSync.Listener { lookChanged() }

    private data class Shown(val cursorSize: CursorSize, val cursorStyle: CursorStyle, val imeBar: ImeBar)

    init {
        sync.addListener(watcher)
    }

    val cursorSize: CursorSize
        get() = sync.values.cursorSize

    val cursorStyle: CursorStyle
        get() = sync.values.cursorStyle

    val imeBar: ImeBar
        get() = sync.values.hintBar

    fun addListener(listener: Listener) {
        listeners.addIfAbsent(listener)
    }

    fun removeListener(listener: Listener) {
        listeners.remove(listener)
    }

    fun chooseCursorSize(size: CursorSize) {
        sync.change(CompanionItem.CURSOR_SIZE, size.wire)
    }

    fun chooseCursorStyle(style: CursorStyle) {
        sync.change(CompanionItem.CURSOR_STYLE, style.wire)
    }

    fun chooseImeBar(bar: ImeBar) {
        sync.change(CompanionItem.HINT_BAR, bar.wire)
    }

    private fun lookChanged() {
        val now = Shown(sync.values.cursorSize, sync.values.cursorStyle, sync.values.hintBar)
        if (now == shown) {
            return
        }
        shown = now
        listeners.forEach { it.changed() }
    }

    private fun migrate() {
        val size = CursorSize.entries.firstOrNull { it.key == legacy.read(CURSOR_SIZE) }
        val style = CursorStyle.entries.firstOrNull { it.key == legacy.read(CURSOR_STYLE) }
        val bar = ImeBar.entries.firstOrNull { it.key == legacy.read(IME_BAR) }
        if (size != null) {
            sync.change(CompanionItem.CURSOR_SIZE, size.wire)
        }
        if (style != null) {
            sync.change(CompanionItem.CURSOR_STYLE, style.wire)
        }
        if (bar != null) {
            sync.change(CompanionItem.HINT_BAR, bar.wire)
        }
        if (legacy.read(CURSOR_SIZE) != null || legacy.read(CURSOR_STYLE) != null || legacy.read(IME_BAR) != null) {
            legacy.write(CURSOR_SIZE, null)
            legacy.write(CURSOR_STYLE, null)
            legacy.write(IME_BAR, null)
        }
    }

    companion object {
        private const val FILE = "options"
        private const val CURSOR_SIZE = "cursorSize"
        private const val CURSOR_STYLE = "cursorStyle"
        private const val IME_BAR = "imeBar"

        @Volatile
        private var shared: PhoneOptions? = null

        fun of(context: Context): PhoneOptions = shared ?: synchronized(this) {
            shared ?: wrap(SettingsSync.of(context), PreferenceSyncStore(context, FILE)).also { shared = it }
        }

        fun wrap(sync: SettingsSync, legacy: SyncStore): PhoneOptions = PhoneOptions(sync, legacy).also { it.migrate() }
    }
}
