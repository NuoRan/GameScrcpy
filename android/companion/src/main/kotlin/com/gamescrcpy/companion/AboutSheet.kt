package com.gamescrcpy.companion

import android.app.Dialog
import android.content.ActivityNotFoundException
import android.content.Intent
import android.content.pm.PackageInfo
import android.content.pm.PackageManager
import android.graphics.Color
import android.graphics.drawable.ColorDrawable
import android.net.Uri
import android.os.Build
import android.view.ViewGroup
import android.view.Window
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.ScrollView

class AboutSheet(private val shell: Shell) {
    private val ui = shell.ui
    private val context = ui.context

    fun show() {
        val dialog = Dialog(context)
        dialog.requestWindowFeature(Window.FEATURE_NO_TITLE)
        val reach = ui.px(SHADOW_REACH)
        val frame = FrameLayout(context).apply {
            clipChildren = false
            clipToPadding = false
            setPadding(reach, reach, reach, reach)
        }
        val sheet = ui.column().apply {
            background = Surface(
                context.resources.displayMetrics.density,
                ui.palette.thick,
                Look.RADIUS_XXL,
                outer = ui.palette.stroke,
                shadows = ui.palette.floatShadow,
            )
        }
        val head = ui.row(Look.SPACE_MD).apply {
            setPaddingRelative(ui.px(SIDE), ui.px(Look.DIALOG_PADDING), ui.px(SIDE_CLOSE), ui.px(Look.SPACE_XS))
        }
        head.addView(ui.tile(R.drawable.ic_info, Hue.ACCENT, TileSize.LG))
        val names = ui.column()
        names.addView(ui.text(TITLE, ui.palette.t1, R.string.app_name))
        names.addView(ui.text(Look.CAP, ui.palette.t3).apply { text = version() })
        head.addView(names, ui.weighted())
        head.addView(ui.iconButton(ButtonKind.GHOST, R.drawable.ic_close, R.string.action_close, ButtonSize.SM).apply {
            setOnClickListener { dialog.dismiss() }
        })
        sheet.addView(head, ui.wide())

        val content = ui.column(Look.SPACE_MD).apply {
            setPaddingRelative(ui.px(SIDE), ui.px(BODY_TOP), ui.px(SIDE), ui.px(BODY_BOTTOM))
        }
        content.addView(ui.text(Look.BODY, ui.palette.t2, R.string.about_text))
        content.addView(ui.button(ButtonKind.CONTROL, R.string.about_help, R.drawable.ic_help, ButtonSize.SM).apply {
            setOnClickListener { browse(context.getString(R.string.about_help_link)) }
        }, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT))
        content.addView(ui.text(Look.MICRO, ui.palette.t3, R.string.about_privacy))
        content.addView(ui.text(Look.TEXT, ui.palette.t2, R.string.about_privacy_text))
        content.addView(ui.text(Look.MICRO, ui.palette.t3, R.string.about_licenses))
        val licenses = ui.card(padding = Look.SPACE_XXS, horizontal = 0f)
        ui.rows(licenses, LICENSES.map { (name, license) ->
            ui.listRow().apply {
                addView(ui.text(Look.LABEL, ui.palette.t1, name), ui.weighted())
                addView(ui.text(Look.CAP, ui.palette.t3, license))
            }
        })
        content.addView(licenses, ui.wide())
        val scroll = ScrollView(context).apply {
            isVerticalScrollBarEnabled = false
            clipToPadding = false
            addView(content, ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT))
        }
        sheet.addView(scroll, ui.wide())
        frame.addView(sheet, FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
            ViewGroup.LayoutParams.WRAP_CONTENT))
        frame.setOnClickListener { dialog.dismiss() }
        sheet.isClickable = true
        dialog.setContentView(frame)
        dialog.window?.setBackgroundDrawable(ColorDrawable(Color.TRANSPARENT))
        dialog.window?.setLayout(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT)
        dialog.window?.setDimAmount(if (ui.palette.dark) SCRIM_DARK else SCRIM_LIGHT)
        dialog.show()
    }

    private fun version(): String {
        val info = packageInfo() ?: return ""
        return context.getString(R.string.about_version, info.versionName.orEmpty(), info.longVersionCode)
    }

    private fun packageInfo(): PackageInfo? = try {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            context.packageManager.getPackageInfo(context.packageName, PackageManager.PackageInfoFlags.of(0))
        } else {
            legacyPackageInfo()
        }
    } catch (e: PackageManager.NameNotFoundException) {
        null
    }

    @Suppress("DEPRECATION")
    private fun legacyPackageInfo(): PackageInfo = context.packageManager.getPackageInfo(context.packageName, 0)

    private fun browse(link: String) {
        try {
            shell.activity.startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(link)))
        } catch (e: ActivityNotFoundException) {
            return
        }
    }

    private companion object {
        const val SHADOW_REACH = 16f
        const val SIDE = 22f
        const val SIDE_CLOSE = 14f
        const val BODY_TOP = 14f
        const val BODY_BOTTOM = 18f
        const val SCRIM_DARK = 0.48f
        const val SCRIM_LIGHT = 0.22f
        val TITLE = TextStyle(17f, 22f, 600)
        val LICENSES = listOf(
            R.string.license_gamescrcpy to R.string.license_apache,
            R.string.license_kotlin to R.string.license_apache,
            R.string.license_camerax to R.string.license_apache,
            R.string.license_lifecycle to R.string.license_apache,
            R.string.license_zxing to R.string.license_apache,
        )
    }
}
