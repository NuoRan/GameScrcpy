package com.gamescrcpy.companion

import android.content.Context
import android.graphics.PixelFormat
import android.hardware.display.DisplayManager
import android.os.Build
import android.util.Log
import android.view.Display
import android.view.Gravity
import android.view.View
import android.view.WindowManager

class TopHint(context: Context, private val onTap: () -> Unit) {
    private val windowContext = windowContextOf(context)
    private val windowManager = windowContext.getSystemService(WindowManager::class.java)
    private var shown: View? = null
    private var refused = false
    private var removalFailed = false

    fun show() {
        if (shown != null) {
            return
        }
        val ui = Ui(windowContext, Look.palette(windowContext, null))
        val pill = ui.text(Look.CAP, ui.palette.t1, R.string.ime_typing_top).apply {
            val density = windowContext.resources.displayMetrics.density
            background = ui.pressable(Surface(density, ui.palette.thick, Look.HINT_BAR_RADIUS, inner = ui.palette.stroke),
                Look.HINT_BAR_RADIUS)
            gravity = Gravity.CENTER_VERTICAL
            setPaddingRelative(ui.px(Look.HINT_BAR_PADDING_H), ui.px(Look.HINT_BAR_PADDING_V),
                ui.px(Look.HINT_BAR_PADDING_H), ui.px(Look.HINT_BAR_PADDING_V))
            ui.lead(this, R.drawable.ic_keyboard, ui.palette.accentText, Look.ICON, Look.HINT_BAR_GAP)
            isClickable = true
            isFocusable = false
            setOnClickListener { onTap() }
        }
        val params = WindowManager.LayoutParams(
            WindowManager.LayoutParams.WRAP_CONTENT,
            WindowManager.LayoutParams.WRAP_CONTENT,
            WindowManager.LayoutParams.TYPE_APPLICATION_OVERLAY,
            WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE,
            PixelFormat.TRANSLUCENT,
        )
        params.gravity = Gravity.TOP or Gravity.CENTER_HORIZONTAL
        params.y = ui.px(Look.SPACE_SM)
        params.title = TITLE
        try {
            windowManager.addView(pill, params)
        } catch (e: RuntimeException) {
            if (!refused) {
                refused = true
                Log.w(TAG, "the typing hint cannot be shown over other apps", e)
            }
            return
        }
        shown = pill
        if (!Look.reducedMotion()) {
            pill.alpha = 0f
            pill.translationY = -Look.dp(windowContext, Look.PAGE_SHIFT)
            pill.animate().alpha(1f).translationY(0f).setDuration(Look.BASE).setInterpolator(Look.standard).start()
        }
    }

    fun hide() {
        val view = shown ?: return
        shown = null
        view.animate().cancel()
        try {
            windowManager.removeViewImmediate(view)
        } catch (e: RuntimeException) {
            if (!removalFailed) {
                removalFailed = true
                Log.w(TAG, "the typing hint could not be taken off the screen", e)
            }
        }
    }

    private companion object {
        const val TAG = "GameScrcpy"
        const val TITLE = "GameScrcpy typing hint"

        fun windowContextOf(context: Context): Context {
            if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R) {
                return context
            }
            val display = context.getSystemService(DisplayManager::class.java)?.getDisplay(Display.DEFAULT_DISPLAY)
                ?: return context
            return context.createDisplayContext(display)
                .createWindowContext(WindowManager.LayoutParams.TYPE_APPLICATION_OVERLAY, null)
        }
    }
}
