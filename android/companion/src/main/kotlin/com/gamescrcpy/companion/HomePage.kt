package com.gamescrcpy.companion

import android.os.SystemClock
import android.view.Gravity
import android.view.View
import android.widget.Chronometer
import android.widget.LinearLayout

class HomePage(shell: Shell) : Page(shell, R.string.app_name) {
    private val toggles = HashMap<Feature, ToggleView>()
    private val tileHolder = ui.row()
    private val name = ui.text(Look.LABEL, ui.palette.t1)
    private val status = Chronometer(context)
    private val reason = ui.text(Look.CAP, ui.palette.t3)
    private val more = ui.iconButton(ButtonKind.GHOST, R.drawable.ic_dots, R.string.action_more, ButtonSize.XS)
    private val scan = ui.button(ButtonKind.CONTROL, R.string.lan_scan, R.drawable.ic_camera, ButtonSize.XS)
    private val again = ui.button(ButtonKind.CONTROL, R.string.lan_connect, 0, ButtonSize.XS)
    private val actions = ui.row(Look.SPACE_SM)
    private val connection = ui.card(gap = Look.SPACE_MD)
    private val switchesHead = ui.row(Look.SPACE_SM)
    private val syncChip = ui.chip(Tone.OK, R.string.synced_with_computer, R.drawable.ic_sync)
    private val switches = ui.card(padding = Look.SPACE_XXS, horizontal = 0f)
    private val missing = ui.card(padding = 0f)
    private val missingText = ui.text(Look.LABEL, ui.palette.warningText)
    private val empty = ui.column(Look.SPACE_MD)
    private var line: (Long) -> String = { "" }

    init {
        head.addView(ui.iconButton(ButtonKind.GHOST, R.drawable.ic_info, R.string.about_title, ButtonSize.SM).apply {
            setOnClickListener { shell.about() }
        })

        val top = ui.row(Look.ROW_GAP)
        top.addView(tileHolder)
        val texts = ui.column()
        texts.addView(name)
        Look.style(status, Look.CAP)
        status.setOnChronometerTickListener { status.text = line(SystemClock.elapsedRealtime() - status.base) }
        texts.addView(status)
        texts.addView(reason)
        top.addView(texts, weighted())
        top.addView(more)
        more.setOnClickListener {
            ui.menu(more, listOf(MenuEntry(R.drawable.ic_unlink, R.string.home_disconnect) { shell.stopCompanion() }))
        }
        connection.addView(top, wide())
        scan.setOnClickListener { shell.scan() }
        again.setOnClickListener { shell.connectNow() }
        actions.addView(scan)
        actions.addView(again)
        connection.addView(actions, wide())
        body.addView(connection, wide())

        switchesHead.addView(ui.text(Look.MICRO, ui.palette.t3, R.string.home_switches), weighted())
        switchesHead.addView(syncChip)
        body.addView(switchesHead, LinearLayout.LayoutParams(wide()).apply {
            setMargins(ui.px(Look.TITLE_SIDE), ui.px(Look.GROUP_TOP), ui.px(Look.TITLE_SIDE), 0)
        })
        ui.rows(switches, Feature.entries.map { feature ->
            val (row, toggle) = ui.switchRow(feature.icon, feature.title,
                shell.sync.values.valueOf(feature.item) != 0) { on ->
                shell.sync.change(feature.item, if (on) 1 else 0)
            }
            toggles[feature] = toggle
            row
        })
        body.addView(switches, wide())

        val warning = ui.listRow()
        warning.addView(ui.icon(R.drawable.ic_shield, ui.palette.warningText))
        warning.addView(missingText, weighted())
        warning.addView(ui.button(ButtonKind.CONTROL, R.string.home_permissions_review, 0, ButtonSize.XS).apply {
            setOnClickListener { shell.open(Page.PERMISSIONS) }
        })
        missing.addView(warning, wide())
        body.addView(missing, wide())

        empty.gravity = Gravity.CENTER
        empty.addView(ui.tile(R.drawable.ic_monitor, Hue.SLATE, TileSize.XL))
        empty.addView(ui.text(Look.SUB, ui.palette.t1, R.string.home_empty).apply { gravity = Gravity.CENTER })
        empty.addView(ui.button(ButtonKind.PRIMARY, R.string.lan_scan, R.drawable.ic_camera).apply {
            setOnClickListener { shell.scan() }
        })
        body.addView(empty, LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f))
    }

    override fun refresh() {
        val sync = shell.sync
        val computer = sync.connected
        val connected = CompanionState.connected
        val lan = CompanionState.lan
        val searching = lan == LanState.SEARCHING || lan == LanState.PAIRING
        val waiting = !connected && (CompanionState.listening || searching)
        val paired = PairingStore(context).all().isNotEmpty()
        val known = sync.known.isNotEmpty() || paired
        val blank = !connected && !waiting && !known

        connection.visibility = if (blank) View.GONE else View.VISIBLE
        switchesHead.visibility = connection.visibility
        switches.visibility = connection.visibility
        empty.visibility = if (blank) View.VISIBLE else View.GONE

        tileHolder.removeAllViews()
        tileHolder.addView(ui.tile(R.drawable.ic_monitor, if (connected) Hue.AZURE else Hue.SLATE, TileSize.LG))
        name.text = when {
            connected && computer != null -> Labels.name(context, computer)
            connected -> context.getString(R.string.home_computer_generic)
            searching -> context.getString(R.string.home_looking)
            else -> Labels.name(context, sync.known.maxByOrNull { it.lastSeen })
        }
        val tone = when {
            connected -> Tone.OK
            waiting -> Tone.WARN
            lan == LanState.FAILED -> Tone.BAD
            else -> Tone.IDLE
        }
        status.setTextColor(if (tone == Tone.IDLE) ui.palette.t3 else ui.palette.ink(tone))
        if (connected) {
            val link = context.getString(Labels.link(computer, CompanionState.lanConnected && !CompanionState.localConnected))
            line = { elapsed -> context.getString(R.string.home_connected_line, link, duration(elapsed)) }
            status.base = CompanionState.connectedClock
            status.text = line(SystemClock.elapsedRealtime() - status.base)
            status.start()
        } else {
            status.stop()
            val state = when {
                searching -> R.string.state_searching
                waiting -> R.string.state_waiting
                lan == LanState.FAILED -> R.string.state_failed
                else -> R.string.state_not_connected
            }
            line = { context.getString(state) }
            status.text = line(0)
        }
        val problem = when {
            connected && computer == null -> context.getString(R.string.home_older_computer)
            connected -> null
            CompanionState.lanProblem != null -> CompanionState.lanProblem
            CompanionState.problem != null -> CompanionState.problem
            lan == LanState.FAILED -> context.getString(R.string.lan_failed)
            else -> null
        }
        reason.visibility = if (problem == null) View.GONE else View.VISIBLE
        reason.text = problem.orEmpty()
        more.visibility = if (connected || waiting) View.VISIBLE else View.GONE
        scan.visibility = if (connected) View.GONE else View.VISIBLE
        again.visibility = if (paired && !CompanionState.lanConnected && !searching) View.VISIBLE else View.GONE
        actions.visibility = if (scan.visibility == View.VISIBLE || again.visibility == View.VISIBLE) {
            View.VISIBLE
        } else {
            View.GONE
        }

        if (computer != null) {
            ui.tintChip(syncChip, Tone.OK, R.drawable.ic_sync)
            syncChip.setText(R.string.synced_with_computer)
        } else {
            ui.tintChip(syncChip, Tone.IDLE)
            syncChip.setText(R.string.state_not_connected)
        }
        val values = sync.values
        for ((feature, toggle) in toggles) {
            val on = values.valueOf(feature.item) != 0
            if (toggle.isChecked() != on) {
                toggle.set(on, animate = true)
            }
        }

        val lacking = PermissionList.missing(PermissionLedger.entries(context))
        missing.visibility = if (lacking.isEmpty() || blank) View.GONE else View.VISIBLE
        missingText.text = context.resources.getQuantityString(R.plurals.permissions_missing, lacking.size, lacking.size)
    }

    private fun duration(elapsed: Long): String {
        val minutes = (elapsed / MILLIS_PER_MINUTE).toInt()
        if (minutes < 1) {
            return context.getString(R.string.home_just_now)
        }
        if (minutes < MINUTES_PER_HOUR) {
            return context.resources.getQuantityString(R.plurals.home_minutes, minutes, minutes)
        }
        val hours = minutes / MINUTES_PER_HOUR
        return context.resources.getQuantityString(R.plurals.home_hours, hours, hours)
    }

    private companion object {
        const val MILLIS_PER_MINUTE = 60_000L
        const val MINUTES_PER_HOUR = 60
    }
}
