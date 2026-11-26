package com.gamescrcpy.companion

import android.view.View
import android.widget.LinearLayout
import android.widget.SeekBar
import com.gamescrcpy.protocol.Enums.CompanionItem
import kotlin.math.roundToInt

class FeaturesPage(shell: Shell) : Page(shell, R.string.features_title) {
    private val toggles = HashMap<Feature, ToggleView>()
    private val cursorPreview = Preview(ui)
    private val hintsPreview = Preview(ui)
    private val barPreview = Preview(ui)
    private val opacityValue = ui.text(Look.CAP, ui.palette.t2)
    private var dragging = false
    private val opacity: SeekBar = ui.slider(
        SyncValues.MIN_OPACITY,
        SyncValues.MAX_OPACITY,
        shell.sync.values.hintOpacity,
        { value ->
            dragging = true
            showOpacity(value)
        },
        { value ->
            dragging = false
            val snapped = ((value / OPACITY_STEP.toFloat()).roundToInt() * OPACITY_STEP)
                .coerceIn(SyncValues.MIN_OPACITY, SyncValues.MAX_OPACITY)
            showOpacity(snapped)
            shell.sync.change(CompanionItem.HINT_OPACITY, snapped)
            refresh()
        },
    )

    init {
        val cursor = card(Feature.CURSOR, cursorPreview)
        option(cursor, R.string.option_cursor_size, ui.segments(
            listOf(R.string.option_small to 0, R.string.option_medium to 0, R.string.option_large to 0),
            CursorSize.entries.indexOf(shell.options.cursorSize),
        ) {
            shell.options.chooseCursorSize(CursorSize.entries[it])
            refresh()
        }, first = true)
        option(cursor, R.string.option_cursor_style, ui.segments(
            listOf(R.string.option_arrow to R.drawable.ic_pointer, R.string.option_dot to R.drawable.ic_dot),
            CursorStyle.entries.indexOf(shell.options.cursorStyle),
        ) {
            shell.options.chooseCursorStyle(CursorStyle.entries[it])
            refresh()
        }, first = false)
        body.addView(cursor, wide())

        val hints = card(Feature.HINTS, hintsPreview)
        val line = ui.row(Look.SPACE_SM)
        opacityValue.minWidth = ui.px(VALUE_WIDTH)
        opacityValue.textAlignment = View.TEXT_ALIGNMENT_VIEW_END
        line.addView(opacity, LinearLayout.LayoutParams(ui.px(SLIDER_WIDTH), LinearLayout.LayoutParams.WRAP_CONTENT))
        line.addView(opacityValue)
        option(hints, R.string.option_opacity, line, first = true)
        showOpacity(shell.sync.values.hintOpacity)
        body.addView(hints, wide())

        val keyboard = card(Feature.KEYBOARD, barPreview)
        option(keyboard, R.string.option_hint_bar, ui.segments(
            listOf(R.string.option_bottom to 0, R.string.option_top to 0),
            ImeBar.entries.indexOf(shell.options.imeBar),
        ) {
            shell.options.chooseImeBar(ImeBar.entries[it])
            refresh()
        }, first = true)
        body.addView(keyboard, wide())

        hintsPreview.showHints()
    }

    private fun card(feature: Feature, preview: Preview): LinearLayout {
        val card = ui.card(padding = Look.CARD_PADDING_TIGHT, horizontal = Look.CARD_PADDING)
        val toggle = ui.toggle(shell.sync.values.valueOf(feature.item) != 0) { on ->
            shell.sync.change(feature.item, if (on) 1 else 0)
        }
        toggles[feature] = toggle
        val head = ui.switchHost(feature.title, toggle)
        head.showDividers = LinearLayout.SHOW_DIVIDER_MIDDLE
        head.dividerDrawable = ui.spacer(Look.FEATURE_HEAD_GAP)
        head.background = null
        head.addView(ui.tile(feature.icon, feature.hue))
        head.addView(ui.text(Look.LABEL, ui.palette.t1, feature.title), weighted())
        head.addView(toggle)
        card.addView(head, wide())
        card.addView(preview.view, LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT,
            ui.px(Look.PREVIEW_HEIGHT)).apply { topMargin = ui.px(Look.PAGE_GAP) })
        return card
    }

    private fun option(card: LinearLayout, label: Int, control: View, first: Boolean) {
        val line = ui.row()
        line.addView(ui.text(Look.CAP, ui.palette.t2, label), weighted())
        line.addView(control)
        card.addView(line, LinearLayout.LayoutParams(wide()).apply {
            topMargin = ui.px(if (first) Look.OPTION_FIRST else Look.OPTION_NEXT)
        })
    }

    private fun showOpacity(value: Int) {
        opacityValue.text = context.getString(R.string.option_percent, value)
    }

    override fun refresh() {
        val values = shell.sync.values
        for ((feature, toggle) in toggles) {
            val on = values.valueOf(feature.item) != 0
            if (toggle.isChecked() != on) {
                toggle.set(on, animate = true)
            }
        }
        if (!dragging && opacity.progress != values.hintOpacity) {
            opacity.progress = values.hintOpacity
            showOpacity(values.hintOpacity)
        }
        cursorPreview.showCursor(shell.options.cursorSize, shell.options.cursorStyle)
        barPreview.showBar(shell.options.imeBar == ImeBar.TOP)
    }

    private companion object {
        const val OPACITY_STEP = 5
        const val VALUE_WIDTH = 36f
        const val SLIDER_WIDTH = 140f
    }
}
