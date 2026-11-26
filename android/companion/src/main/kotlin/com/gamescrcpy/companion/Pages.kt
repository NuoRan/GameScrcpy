package com.gamescrcpy.companion

import android.app.Activity
import android.content.Context
import android.view.ViewGroup
import android.widget.LinearLayout
import android.widget.ScrollView
import com.gamescrcpy.protocol.Enums.CompanionItem
import com.gamescrcpy.protocol.Enums.ComputerLink

interface Shell {
    val activity: Activity
    val ui: Ui
    val sync: SettingsSync
    val options: PhoneOptions

    fun open(page: Int)

    fun scan()

    fun connectNow()

    fun stopCompanion()

    fun about()

    fun ask(permission: String): Boolean
}

abstract class Page(protected val shell: Shell, title: Int) {
    protected val ui: Ui = shell.ui
    protected val context: Context = ui.context
    protected val head: LinearLayout = ui.row(Look.SPACE_SM)
    protected val body: LinearLayout = ui.column(Look.PAGE_GAP)

    val view: ScrollView = ScrollView(context).apply {
        isFillViewport = true
        isVerticalScrollBarEnabled = false
        clipToPadding = false
        addView(body, ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT))
    }

    init {
        head.addView(ui.text(Look.TITLE, ui.palette.t1, title).apply { isFocusable = true }, ui.weighted())
        body.addView(head, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
            ViewGroup.LayoutParams.WRAP_CONTENT).apply {
            setMargins(ui.px(Look.TITLE_SIDE), ui.px(Look.TITLE_TOP), ui.px(Look.TITLE_SIDE), 0)
        })
        inset(0)
    }

    fun inset(top: Int) {
        val side = ui.px(Look.PAGE_SIDE)
        body.setPaddingRelative(side, top + ui.px(Look.PAGE_TOP), side, ui.px(Look.PAGE_TOP))
    }

    abstract fun refresh()

    protected fun wide(): LinearLayout.LayoutParams = ui.wide()

    protected fun weighted(): LinearLayout.LayoutParams = ui.weighted()

    companion object {
        const val HOME = 0
        const val FEATURES = 1
        const val COMPUTERS = 2
        const val PERMISSIONS = 3
    }
}

enum class Feature(val item: CompanionItem, val title: Int, val icon: Int, val hue: Hue) {
    CURSOR(CompanionItem.CURSOR, R.string.feature_cursor, R.drawable.ic_pointer, Hue.LIME),
    KEYBOARD(CompanionItem.IME, R.string.feature_keyboard, R.drawable.ic_keyboard, Hue.AZURE),
    HINTS(CompanionItem.HINTS, R.string.feature_hints, R.drawable.ic_eye, Hue.TEAL),
    AUTO_CONNECT(CompanionItem.AUTO_CONNECT, R.string.feature_auto_connect, R.drawable.ic_refresh, Hue.AMBER),
}

object Labels {
    fun link(computer: KnownComputer?, overLan: Boolean): Int = when {
        computer?.link == ComputerLink.USB -> R.string.link_usb
        computer?.link == ComputerLink.WIRELESS -> R.string.link_wireless
        computer?.link == ComputerLink.LAN || overLan -> R.string.link_lan
        else -> R.string.link_adb
    }

    fun name(context: Context, computer: KnownComputer?): String =
        computer?.name?.takeIf { it.isNotBlank() } ?: context.getString(R.string.computer_unnamed)
}
