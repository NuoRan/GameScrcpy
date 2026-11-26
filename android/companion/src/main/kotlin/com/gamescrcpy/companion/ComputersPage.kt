package com.gamescrcpy.companion

import android.text.format.DateFormat
import android.view.Gravity
import android.view.View
import android.widget.LinearLayout
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

class ComputersPage(shell: Shell) : Page(shell, R.string.computers_title) {
    private val list = ui.column(Look.PAGE_GAP)

    init {
        body.addView(list, wide())
        val scan = ui.card(padding = Look.SCAN_PADDING_V, horizontal = Look.SCAN_PADDING_H, gap = Look.SCAN_GAP)
        scan.gravity = Gravity.CENTER_HORIZONTAL
        scan.addView(ui.tile(R.drawable.ic_qr, Hue.ACCENT, TileSize.XL))
        scan.addView(ui.text(Look.LABEL, ui.palette.t1, R.string.computers_scan_title).apply { gravity = Gravity.CENTER })
        scan.addView(ui.text(Look.CAP, ui.palette.t3, R.string.computers_scan_where).apply { gravity = Gravity.CENTER })
        scan.addView(ui.button(ButtonKind.PRIMARY, R.string.computers_scan, R.drawable.ic_camera, ButtonSize.SM).apply {
            setOnClickListener { shell.scan() }
        })
        body.addView(scan, wide())
    }

    override fun refresh() {
        list.removeAllViews()
        val entries = ComputerList.entries(shell.sync, PairingStore(context).all(), shell.sync.connected?.id)
        for (entry in entries) {
            list.addView(entry(entry), wide())
        }
        list.visibility = if (entries.isEmpty()) View.GONE else View.VISIBLE
    }

    private fun entry(entry: ComputerEntry): View {
        val card = ui.card(padding = Look.CARD_PADDING_TIGHT, horizontal = Look.CARD_PADDING)
        val line = ui.row(Look.ROW_GAP)
        line.addView(ui.tile(R.drawable.ic_monitor, if (entry.connected) Hue.AZURE else Hue.SLATE, TileSize.LG))
        val texts = ui.column()
        val title = if (entry.name.isNotBlank()) {
            entry.name
        } else if (entry.id.isEmpty()) {
            context.getString(R.string.computers_lan_only)
        } else {
            context.getString(R.string.computer_unnamed)
        }
        texts.addView(ui.text(Look.LABEL, ui.palette.t1).apply { text = title })
        texts.addView(ui.text(Look.CAP, if (entry.connected) ui.palette.successText else ui.palette.t3).apply {
            text = facts(entry)
        })
        line.addView(texts, weighted())
        val forget = MenuEntry(R.drawable.ic_trash, R.string.computers_remove, danger = true) { remove(entry, title) }
        if (ComputerList.connectable(entry)) {
            line.addView(ui.button(ButtonKind.CONTROL, R.string.computers_connect, 0, ButtonSize.XS).apply {
                setOnClickListener { shell.connectNow() }
            })
            card.setOnLongClickListener {
                ui.menu(card, listOf(forget))
                true
            }
        } else {
            val more = ui.iconButton(ButtonKind.GHOST, R.drawable.ic_dots, R.string.action_more, ButtonSize.XS)
            val entries = if (entry.connected) {
                listOf(MenuEntry(R.drawable.ic_unlink, R.string.home_disconnect) { shell.stopCompanion() }, forget)
            } else {
                listOf(forget)
            }
            more.setOnClickListener { ui.menu(more, entries) }
            line.addView(more)
        }
        card.addView(line, wide())
        return card
    }

    private fun facts(entry: ComputerEntry): String {
        if (entry.connected) {
            val link = context.getString(Labels.link(shell.sync.connected, CompanionState.lanConnected &&
                !CompanionState.localConnected))
            return context.getString(R.string.computers_connected_line, link)
        }
        val parts = ArrayList<String>()
        if (entry.lastSeen > 0) {
            val pattern = DateFormat.getBestDateTimePattern(Locale.getDefault(), DATE_SKELETON)
            parts += SimpleDateFormat(pattern, Locale.getDefault()).format(Date(entry.lastSeen))
        }
        if (entry.address.isNotEmpty()) {
            parts += entry.address.substringBeforeLast(':')
        }
        if (parts.isEmpty()) {
            return context.getString(Labels.link(null, entry.paired))
        }
        return context.getString(R.string.computers_last_line, parts.joinToString(SEPARATOR))
    }

    private fun remove(entry: ComputerEntry, title: String) {
        ui.confirm(context.getString(R.string.computers_remove_title, title), R.string.computers_remove_text,
            R.string.computers_remove) {
            if (entry.id.isNotEmpty()) {
                shell.sync.forget(entry.id)
            }
            if (entry.paired) {
                PairingStore(context).forget(entry.pc)
            }
            refresh()
        }
    }

    private companion object {
        const val DATE_SKELETON = "MMdd"
        const val SEPARATOR = " · "
    }
}
