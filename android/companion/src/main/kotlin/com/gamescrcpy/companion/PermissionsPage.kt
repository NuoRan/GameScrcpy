package com.gamescrcpy.companion

import android.Manifest
import android.content.ActivityNotFoundException
import android.content.Intent
import android.net.Uri
import android.os.Build
import android.provider.Settings
import android.view.View
import android.view.inputmethod.InputMethodManager
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.TextView

class PermissionsPage(shell: Shell) : Page(shell, R.string.permissions_title) {
    private enum class Kind(val title: Int, val use: Int, val icon: Int) {
        OVERLAY(R.string.perm_overlay, R.string.perm_overlay_about, R.drawable.ic_pointer),
        INPUT_METHOD(R.string.perm_input_method, R.string.perm_input_method_about, R.drawable.ic_keyboard),
        NOTIFICATIONS(R.string.perm_notifications, R.string.perm_notifications_about, R.drawable.ic_bell),
        CAMERA(R.string.perm_camera, R.string.perm_camera_about, R.drawable.ic_camera),
        CAPTURE(R.string.perm_capture, R.string.perm_capture_about, R.drawable.ic_image),
    }

    private val summary = ui.text(Look.CAP, ui.palette.warningText)
    private val ends = HashMap<Kind, FrameLayout>()

    init {
        body.addView(summary, LinearLayout.LayoutParams(wide()).apply {
            setMargins(ui.px(Look.TITLE_SIDE), 0, ui.px(Look.TITLE_SIDE), 0)
        })
        val card = ui.card(padding = Look.SPACE_XXS, horizontal = 0f)
        ui.rows(card, Kind.entries.map { row(it) })
        body.addView(card, wide())
    }

    private fun row(kind: Kind): View {
        val line = ui.listRow(Look.ROW_TALL)
        line.addView(ui.icon(kind.icon, ui.palette.t2))
        val texts = ui.column()
        texts.addView(ui.text(Look.LABEL, ui.palette.t1, kind.title))
        texts.addView(ui.text(Look.CAP, ui.palette.t3, kind.use))
        line.addView(texts, weighted())
        val end = FrameLayout(context)
        ends[kind] = end
        line.addView(end)
        return line
    }

    private fun granted(): TextView = ui.chip(Tone.OK, R.string.perm_allowed)

    private fun action(label: Int, run: () -> Unit): TextView =
        ui.button(ButtonKind.CONTROL, label, 0, ButtonSize.XS).apply { setOnClickListener { run() } }

    private fun open(intent: Intent) {
        try {
            shell.activity.startActivity(intent)
        } catch (e: ActivityNotFoundException) {
            shell.activity.startActivity(Intent(Settings.ACTION_SETTINGS))
        }
    }

    private fun grant(id: PermissionId) {
        if (id == PermissionId.NOTIFICATIONS && Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU &&
            shell.ask(Manifest.permission.POST_NOTIFICATIONS)
        ) {
            return
        }
        open(PermissionLedger.grantIntent(context, id))
    }

    override fun refresh() {
        val entries = PermissionLedger.entries(context)
        val missing = PermissionList.missing(entries)
        if (missing.isEmpty()) {
            summary.setTextColor(ui.palette.successText)
            summary.setText(R.string.permissions_all)
        } else {
            summary.setTextColor(ui.palette.warningText)
            summary.text = context.resources.getQuantityString(R.plurals.permissions_missing, missing.size, missing.size)
        }
        for ((kind, end) in ends) {
            end.removeAllViews()
            end.addView(state(kind))
        }
    }

    private fun state(kind: Kind): View = when (kind) {
        Kind.OVERLAY -> if (PhonePermissions.overlay(context)) granted() else action(R.string.perm_grant) {
            grant(PermissionId.OVERLAY)
        }
        Kind.NOTIFICATIONS -> if (PhonePermissions.notifications(context)) granted() else action(R.string.perm_grant) {
            grant(PermissionId.NOTIFICATIONS)
        }
        Kind.INPUT_METHOD -> when (PhonePermissions.ime(context)) {
            ImeStatus.CHOSEN -> ui.chip(Tone.OK, R.string.perm_ime_chosen)
            ImeStatus.ENABLED -> action(R.string.ime_choose) {
                context.getSystemService(InputMethodManager::class.java)?.showInputMethodPicker()
            }
            ImeStatus.OFF -> action(R.string.perm_grant) { grant(PermissionId.INPUT_METHOD) }
        }
        Kind.CAMERA -> if (PhonePermissions.camera(context)) granted() else action(R.string.perm_grant) {
            if (!shell.ask(Manifest.permission.CAMERA)) {
                open(Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
                    Uri.fromParts("package", context.packageName, null)))
            }
        }
        Kind.CAPTURE -> if (PhonePermissions.capture(context)) {
            ui.chip(Tone.OK, R.string.perm_capture_ready)
        } else {
            action(R.string.perm_grant) { grant(PermissionId.OVERLAY) }
        }
    }
}
