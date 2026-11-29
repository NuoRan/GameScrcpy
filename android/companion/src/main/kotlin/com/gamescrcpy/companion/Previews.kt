package com.gamescrcpy.companion

import android.graphics.Outline
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.view.ViewOutlineProvider
import android.widget.FrameLayout
import android.widget.ImageView
import com.gamescrcpy.protocol.Enums.KeyHintShape
import kotlin.math.max
import kotlin.math.roundToInt

class Preview(private val ui: Ui) {
    private val context = ui.context
    val view = FrameLayout(context)
    private val art = ImageView(context).apply {
        setImageResource(R.drawable.art_shooter)
        scaleType = ImageView.ScaleType.CENTER_CROP
    }
    private val dim = View(context).apply { setBackgroundColor(Look.PREVIEW_DIM) }
    private val cursor = CursorView(context)
    private val hints = KeyHintView(context)
    private val bar = ui.text(Look.CAP, ui.palette.t1, R.string.ime_typing).apply {
        gravity = Gravity.CENTER_VERTICAL
        background = Surface(
            context.resources.displayMetrics.density,
            ui.palette.thick,
            Look.HINT_BAR_RADIUS,
            shadows = ui.palette.floatShadow,
        )
        setPaddingRelative(ui.px(Look.HINT_BAR_PADDING_H), ui.px(Look.HINT_BAR_PADDING_V), ui.px(Look.HINT_BAR_PADDING_H),
            ui.px(Look.HINT_BAR_PADDING_V))
        ui.lead(this, R.drawable.ic_keyboard, ui.palette.accentText, Look.ICON, Look.HINT_BAR_GAP)
    }

    init {
        view.importantForAccessibility = View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS
        view.clipToOutline = true
        view.outlineProvider = object : ViewOutlineProvider() {
            override fun getOutline(view: View, outline: Outline) {
                outline.setRoundRect(0, 0, view.width, view.height, Look.dp(view.context, Look.RADIUS_LG))
            }
        }
        view.addView(art, FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT))
        view.addView(dim, FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT))
        cursor.visibility = View.GONE
        view.addView(cursor, FrameLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT,
            ViewGroup.LayoutParams.WRAP_CONTENT))
        hints.visibility = View.GONE
        view.addView(hints, FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
            ViewGroup.LayoutParams.MATCH_PARENT))
        bar.visibility = View.GONE
        view.addView(bar, FrameLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT,
            ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.CENTER_HORIZONTAL or Gravity.BOTTOM))
        view.addOnLayoutChangeListener { _, left, top, right, bottom, oldLeft, oldTop, oldRight, oldBottom ->
            if (right - left != oldRight - oldLeft || bottom - top != oldBottom - oldTop) {
                place()
            }
        }
    }

    fun showCursor(size: CursorSize, style: CursorStyle) {
        cursor.setLook(size, style)
        cursor.visibility = View.VISIBLE
        place()
    }

    fun showHints() {
        hints.setItems(sampleHints(context.getString(R.string.preview_left_button)))
        hints.alpha = 1f
        hints.visibility = View.VISIBLE
        place()
    }

    fun showBar(top: Boolean) {
        bar.visibility = View.VISIBLE
        val gap = ui.px(Look.SPACE_SM)
        bar.layoutParams = FrameLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT,
            ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.CENTER_HORIZONTAL or if (top) Gravity.TOP else Gravity.BOTTOM)
            .apply {
                topMargin = gap
                bottomMargin = gap
            }
    }

    private fun place() {
        val width = view.width
        val height = view.height
        if (width <= 0 || height <= 0) {
            return
        }
        cursor.translationX = width * CURSOR_LEFT
        cursor.translationY = height * CURSOR_TOP
        val scale = max(width / ART_WIDTH, height / ART_HEIGHT)
        val shownWidth = (ART_WIDTH * scale).roundToInt()
        val shownHeight = (ART_HEIGHT * scale).roundToInt()
        hints.setGeometry(OverlayGeometry(shownWidth, shownHeight, (shownWidth - width) / 2, (shownHeight - height) / 2,
            width, height))
    }

    private companion object {
        const val ART_WIDTH = 200f
        const val ART_HEIGHT = 90f
        const val CURSOR_LEFT = 0.46f
        const val CURSOR_TOP = 0.34f
        const val FULL = 65535

        fun at(value: Float, size: Float): Int = (value / size * FULL).roundToInt()

        fun sampleHints(leftButton: String): List<HintItem> = listOf(
            HintItem(KeyHintShape.RING, at(29f, ART_WIDTH), at(69.5f, ART_HEIGHT), at(24.5f, ART_WIDTH),
                at(24.5f, ART_HEIGHT), ""),
            HintItem(KeyHintShape.KEY, at(29f, ART_WIDTH), at(69.5f, ART_HEIGHT), 0, 0, "WASD"),
            HintItem(KeyHintShape.TAP, at(178.5f, ART_WIDTH), at(69.5f, ART_HEIGHT), 0, 0, leftButton),
            HintItem(KeyHintShape.TAP, at(165.25f, ART_WIDTH), at(57.75f, ART_HEIGHT), 0, 0, "F"),
            HintItem(KeyHintShape.TAP, at(161.5f, ART_WIDTH), at(78.5f, ART_HEIGHT), 0, 0, "R"),
        )
    }
}
