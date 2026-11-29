package com.gamescrcpy.companion

import android.animation.ValueAnimator
import android.app.Dialog
import android.content.Context
import android.content.res.ColorStateList
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.drawable.ColorDrawable
import android.graphics.drawable.Drawable
import android.graphics.drawable.GradientDrawable
import android.graphics.drawable.RippleDrawable
import android.os.Build
import android.text.TextUtils
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.view.Window
import android.view.accessibility.AccessibilityEvent
import android.view.accessibility.AccessibilityNodeInfo
import android.widget.Button
import android.widget.Checkable
import android.widget.FrameLayout
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.PopupWindow
import android.widget.SeekBar
import android.widget.Switch
import android.widget.TextView

enum class ButtonKind { PRIMARY, CONTROL, GHOST, DANGER }

enum class ButtonSize(val height: Float, val padding: Float, val gap: Float, val radius: Float, val style: TextStyle) {
    MD(Look.BUTTON_HEIGHT, Look.BUTTON_PADDING, Look.BUTTON_GAP, Look.RADIUS_MD, Look.BUTTON),
    SM(Look.BUTTON_SM_HEIGHT, Look.BUTTON_SM_PADDING, Look.BUTTON_SM_GAP, Look.RADIUS_MD, Look.BUTTON_SM),
    XS(Look.BUTTON_XS_HEIGHT, Look.BUTTON_XS_PADDING, Look.BUTTON_XS_GAP, Look.RADIUS_SM, Look.BUTTON_XS),
}

enum class TileSize(val size: Float, val radius: Float, val icon: Float) {
    SM(Look.TILE_SM, Look.TILE_SM_RADIUS, Look.TILE_SM_ICON),
    MD(Look.TILE, Look.TILE_RADIUS, Look.TILE_ICON),
    LG(Look.TILE_LG, Look.TILE_LG_RADIUS, Look.TILE_LG_ICON),
    XL(Look.TILE_XL, Look.TILE_XL_RADIUS, Look.TILE_XL_ICON),
}

class MenuEntry(val icon: Int, val label: Int, val danger: Boolean = false, val chosen: () -> Unit)

class ToggleView(context: Context) : View(context), Checkable {
    var palette: Palette = Palette.night()
        set(value) {
            field = value
            invalidate()
        }
    var onToggle: ((Boolean) -> Unit)? = null

    private var on = false
    private var position = 0f
    private var animator: ValueAnimator? = null
    private val trackWidth = Look.dp(context, Look.SWITCH_WIDTH)
    private val trackHeight = Look.dp(context, Look.SWITCH_HEIGHT)
    private val knobSize = Look.dp(context, Look.SWITCH_KNOB)
    private val knobInset = Look.dp(context, Look.SWITCH_INSET)
    private val stroke = Look.dp(context, Look.STROKE)
    private val rect = RectF()
    private val fill = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.FILL }
    private val ring = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.STROKE }
    private val knob = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.FILL }

    init {
        importantForAccessibility = IMPORTANT_FOR_ACCESSIBILITY_NO
    }

    override fun isChecked(): Boolean = on

    override fun setChecked(checked: Boolean) {
        set(checked, animate = false)
    }

    override fun toggle() {
        set(!on, animate = true)
        onToggle?.invoke(on)
    }

    fun set(checked: Boolean, animate: Boolean) {
        if (checked == on && animator == null) {
            return
        }
        on = checked
        animator?.cancel()
        animator = null
        val target = if (checked) 1f else 0f
        if (!animate || Look.reducedMotion() || !isAttachedToWindow) {
            position = target
            invalidate()
            return
        }
        animator = ValueAnimator.ofFloat(position, target).apply {
            duration = Look.SLOW
            interpolator = Look.spring
            addUpdateListener {
                position = it.animatedValue as Float
                invalidate()
            }
            start()
        }
    }

    override fun onMeasure(widthMeasureSpec: Int, heightMeasureSpec: Int) {
        setMeasuredDimension(Math.round(trackWidth), Math.round(trackHeight))
    }

    override fun onDraw(canvas: Canvas) {
        val radius = trackHeight / 2
        rect.set(0f, 0f, trackWidth, trackHeight)
        fill.color = if (on) palette.accent else palette.well
        canvas.drawRoundRect(rect, radius, radius, fill)
        if (!on) {
            ring.strokeWidth = stroke
            ring.color = palette.strokeStrong
            rect.inset(stroke / 2, stroke / 2)
            canvas.drawRoundRect(rect, radius - stroke / 2, radius - stroke / 2, ring)
        }
        val travel = trackWidth - knobSize - 2 * knobInset
        knob.color = if (on) Look.WHITE else palette.t2
        canvas.drawCircle(knobInset + knobSize / 2 + position * travel, trackHeight / 2, knobSize / 2, knob)
    }
}

class Ui(val context: Context, val palette: Palette) {
    private val density = context.resources.displayMetrics.density

    fun px(value: Float): Int = Look.px(context, value)

    fun text(style: TextStyle, color: Int, resource: Int = 0): TextView = TextView(context).apply {
        Look.style(this, style)
        setTextColor(color)
        if (resource != 0) {
            setText(resource)
        }
    }

    fun column(gap: Float = 0f): LinearLayout = LinearLayout(context).apply {
        orientation = LinearLayout.VERTICAL
        clipChildren = false
        clipToPadding = false
        if (gap > 0f) {
            showDividers = LinearLayout.SHOW_DIVIDER_MIDDLE
            dividerDrawable = spacer(gap)
        }
    }

    fun row(gap: Float = 0f): LinearLayout = LinearLayout(context).apply {
        orientation = LinearLayout.HORIZONTAL
        gravity = Gravity.CENTER_VERTICAL
        clipChildren = false
        clipToPadding = false
        if (gap > 0f) {
            showDividers = LinearLayout.SHOW_DIVIDER_MIDDLE
            dividerDrawable = spacer(gap)
        }
    }

    fun spacer(size: Float): Drawable = GradientDrawable().apply {
        setColor(Color.TRANSPARENT)
        setSize(px(size), px(size))
    }

    fun wide(): LinearLayout.LayoutParams =
        LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT)

    fun weighted(): LinearLayout.LayoutParams = LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f)

    fun cardSurface(): Drawable = Surface(
        density,
        palette.card,
        Look.RADIUS_LG,
        glint = Glint(palette.glint, Look.GLINT_CARD_ANGLE, Look.GLINT_CARD_REACH),
        shadows = palette.cardShadow,
    )

    fun card(padding: Float = Look.CARD_PADDING, horizontal: Float = padding, gap: Float = 0f): LinearLayout =
        column(gap).apply {
            background = cardSurface()
            setPaddingRelative(px(horizontal), px(padding), px(horizontal), px(padding))
        }

    fun icon(resource: Int, color: Int, size: Float = Look.ICON): ImageView = ImageView(context).apply {
        setImageResource(resource)
        imageTintList = ColorStateList.valueOf(color)
        importantForAccessibility = View.IMPORTANT_FOR_ACCESSIBILITY_NO
        layoutParams = LinearLayout.LayoutParams(px(size), px(size))
    }

    fun tile(resource: Int, hue: Hue, size: TileSize = TileSize.MD): FrameLayout = FrameLayout(context).apply {
        background = Surface(density, palette.tileFill(hue), size.radius)
        importantForAccessibility = View.IMPORTANT_FOR_ACCESSIBILITY_NO
        val image = ImageView(context).apply {
            setImageResource(resource)
            imageTintList = ColorStateList.valueOf(palette.tileInk(hue))
        }
        addView(image, FrameLayout.LayoutParams(px(size.icon), px(size.icon), Gravity.CENTER))
        layoutParams = LinearLayout.LayoutParams(px(size.size), px(size.size))
    }

    fun divider(): View = View(context).apply {
        setBackgroundColor(palette.divider)
        importantForAccessibility = View.IMPORTANT_FOR_ACCESSIBILITY_NO
        layoutParams = LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, px(Look.STROKE))
    }

    fun pressable(content: Drawable?, radius: Float, pill: Boolean = false): Drawable =
        RippleDrawable(ColorStateList.valueOf(palette.press), content, Surface(density, Look.WHITE, radius, pill = pill))

    fun listRow(minimum: Float = Look.ROW_MIN): LinearLayout = row(Look.ROW_GAP).apply {
        minimumHeight = px(minimum)
        setPaddingRelative(px(Look.CARD_PADDING), px(Look.ROW_PADDING_V), px(Look.CARD_PADDING), px(Look.ROW_PADDING_V))
    }

    fun rows(card: LinearLayout, items: List<View>) {
        items.forEachIndexed { index, item ->
            if (index > 0) {
                card.addView(divider())
            }
            card.addView(item, wide())
        }
    }

    fun toggle(checked: Boolean, onToggle: (Boolean) -> Unit): ToggleView = ToggleView(context).apply {
        palette = this@Ui.palette
        setChecked(checked)
        this.onToggle = onToggle
    }

    fun switchHost(label: Int, toggle: ToggleView): LinearLayout {
        val line = object : LinearLayout(context) {
            override fun getAccessibilityClassName(): CharSequence = Switch::class.java.name

            override fun onInitializeAccessibilityNodeInfo(info: AccessibilityNodeInfo) {
                super.onInitializeAccessibilityNodeInfo(info)
                info.isCheckable = true
                checkedState(info, toggle.isChecked())
            }

            override fun onInitializeAccessibilityEvent(event: AccessibilityEvent) {
                super.onInitializeAccessibilityEvent(event)
                event.isChecked = toggle.isChecked()
            }
        }
        line.orientation = LinearLayout.HORIZONTAL
        line.gravity = Gravity.CENTER_VERTICAL
        line.clipChildren = false
        line.isClickable = true
        line.isFocusable = true
        line.contentDescription = context.getString(label)
        line.background = pressable(null, 0f)
        line.setOnClickListener { toggle.toggle() }
        return line
    }

    private fun checkedState(info: AccessibilityNodeInfo, on: Boolean) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.BAKLAVA) {
            val state = if (on) AccessibilityNodeInfo.CHECKED_STATE_TRUE else AccessibilityNodeInfo.CHECKED_STATE_FALSE
            info.setChecked(state)
        } else {
            legacyCheckedState(info, on)
        }
    }

    @Suppress("DEPRECATION")
    private fun legacyCheckedState(info: AccessibilityNodeInfo, on: Boolean) {
        info.isChecked = on
    }

    fun switchRow(iconRes: Int, label: Int, checked: Boolean, onToggle: (Boolean) -> Unit): Pair<LinearLayout, ToggleView> {
        val toggle = toggle(checked, onToggle)
        val line = switchHost(label, toggle)
        line.showDividers = LinearLayout.SHOW_DIVIDER_MIDDLE
        line.dividerDrawable = spacer(Look.ROW_GAP)
        line.minimumHeight = px(Look.ROW_MIN)
        line.setPaddingRelative(px(Look.CARD_PADDING), px(Look.ROW_PADDING_V), px(Look.CARD_PADDING), px(Look.ROW_PADDING_V))
        line.addView(icon(iconRes, palette.t2))
        line.addView(text(Look.LABEL, palette.t1, label), weighted())
        line.addView(toggle)
        return line to toggle
    }

    fun chip(tone: Tone, resource: Int = 0, iconRes: Int = 0): TextView = text(Look.CHIP, palette.ink(tone), resource).apply {
        gravity = Gravity.CENTER_VERTICAL
        minHeight = px(Look.CHIP_HEIGHT)
        minimumHeight = minHeight
        maxLines = 1
        setPaddingRelative(px(Look.CHIP_PADDING), 0, px(Look.CHIP_PADDING), 0)
        tintChip(this, tone, iconRes)
    }

    fun tintChip(chip: TextView, tone: Tone, iconRes: Int = 0) {
        chip.setTextColor(palette.ink(tone))
        chip.background = Surface(density, palette.chipFill(tone), 0f, pill = true)
        lead(chip, iconRes, palette.ink(tone), Look.ICON_CHIP, Look.CHIP_GAP)
    }

    fun lead(view: TextView, iconRes: Int, color: Int, size: Float = Look.ICON, gap: Float = Look.BUTTON_GAP) {
        if (iconRes == 0) {
            view.setCompoundDrawablesRelative(null, null, null, null)
            return
        }
        val drawable = context.getDrawable(iconRes)?.mutate() ?: return
        drawable.setTint(color)
        drawable.setBounds(0, 0, px(size), px(size))
        view.setCompoundDrawablesRelative(drawable, null, null, null)
        view.compoundDrawablePadding = px(gap)
    }

    fun button(kind: ButtonKind, resource: Int, iconRes: Int = 0, size: ButtonSize = ButtonSize.MD): TextView =
        Button(context).apply {
            Look.style(this, size.style)
            isAllCaps = false
            stateListAnimator = null
            minWidth = 0
            minimumWidth = 0
            setTextColor(inkOf(kind))
            if (resource != 0) {
                setText(resource)
            }
            gravity = Gravity.CENTER
            minHeight = px(size.height)
            minimumHeight = minHeight
            setPaddingRelative(px(size.padding), 0, px(size.padding), 0)
            background = pressable(faceOf(kind, size), size.radius)
            maxLines = 1
            ellipsize = TextUtils.TruncateAt.END
            lead(this, iconRes, inkOf(kind), Look.ICON, size.gap)
        }

    fun iconButton(kind: ButtonKind, iconRes: Int, label: Int, size: ButtonSize = ButtonSize.MD): FrameLayout =
        FrameLayout(context).apply {
            background = pressable(faceOf(kind, size), size.radius)
            isClickable = true
            isFocusable = true
            contentDescription = context.getString(label)
            addView(icon(iconRes, inkOf(kind)), FrameLayout.LayoutParams(px(Look.ICON), px(Look.ICON), Gravity.CENTER))
            layoutParams = LinearLayout.LayoutParams(px(size.height), px(size.height))
        }

    fun segments(labels: List<Pair<Int, Int>>, selected: Int, onPick: (Int) -> Unit): LinearLayout {
        val group = LinearLayout(context).apply {
            orientation = LinearLayout.HORIZONTAL
            clipChildren = false
            background = Surface(density, palette.well, Look.SEGMENT_RADIUS, inner = palette.wellStroke)
            val inner = px(Look.SEGMENT_PADDING)
            setPadding(inner, inner, inner, inner)
        }
        val items = labels.mapIndexed { index, (label, iconRes) ->
            text(Look.SEGMENT, palette.t2, label).apply {
                gravity = Gravity.CENTER
                minHeight = px(Look.SEGMENT_HEIGHT)
                minimumHeight = minHeight
                isClickable = true
                isFocusable = true
                maxLines = 1
                setPaddingRelative(px(Look.SEGMENT_ITEM_PADDING), 0, px(Look.SEGMENT_ITEM_PADDING), 0)
                group.addView(this, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, px(Look.SEGMENT_HEIGHT)))
                tag = iconRes
            }
        }
        fun thumb(): Drawable = Surface(
            density,
            palette.thumb,
            Look.SEGMENT_THUMB_RADIUS,
            outer = if (palette.dark) 0 else SEGMENT_RING_LIGHT,
            topLight = if (palette.dark) palette.glintSoft else 0,
            shadows = if (palette.dark) palette.controlShadow else listOf(Shadow(SEGMENT_SHADOW_LIGHT, 1f, 3f, 0f)),
        )
        fun mark(chosen: Int) {
            items.forEachIndexed { index, item ->
                val on = index == chosen
                item.isSelected = on
                val ink = if (on) palette.t1 else palette.t2
                item.setTextColor(ink)
                lead(item, item.tag as Int, ink, Look.ICON, Look.SEGMENT_GAP)
                item.background = if (on) thumb() else pressable(null, Look.SEGMENT_THUMB_RADIUS)
            }
        }
        mark(selected)
        items.forEachIndexed { index, item ->
            item.setOnClickListener {
                mark(index)
                onPick(index)
            }
        }
        return group
    }

    fun slider(minimum: Int, maximum: Int, value: Int, onMove: (Int) -> Unit, onSet: (Int) -> Unit): SeekBar =
        SeekBar(context).apply {
            min = minimum
            max = maximum
            progress = value
            splitTrack = false
            val track = Surface(density, palette.well, 0f, pill = true, inner = palette.wellStroke)
            progressDrawable = android.graphics.drawable.LayerDrawable(arrayOf(track, SliderFill(palette.accent))).apply {
                setId(0, android.R.id.background)
                setId(1, android.R.id.progress)
                for (layer in 0..1) {
                    setLayerGravity(layer, Gravity.CENTER_VERTICAL or Gravity.FILL_HORIZONTAL)
                    setLayerHeight(layer, px(SLIDER_TRACK))
                }
            }
            thumb = Surface(
                density,
                Look.WHITE,
                0f,
                pill = true,
                outer = SLIDER_KNOB_RING,
                shadows = listOf(Shadow(SLIDER_KNOB_SHADOW, 1f, 4f, 0f)),
                size = SLIDER_KNOB,
            )
            thumbOffset = px(SLIDER_KNOB) / 2
            minimumHeight = px(Look.ROW_MIN)
            setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
                private var touching = false

                override fun onProgressChanged(seekBar: SeekBar, progress: Int, fromUser: Boolean) {
                    if (fromUser) {
                        onMove(progress)
                        if (!touching) {
                            onSet(progress)
                        }
                    }
                }

                override fun onStartTrackingTouch(seekBar: SeekBar) {
                    touching = true
                }

                override fun onStopTrackingTouch(seekBar: SeekBar) {
                    touching = false
                    onSet(seekBar.progress)
                }
            })
        }

    fun menu(anchor: View, entries: List<MenuEntry>) {
        val reach = px(MENU_SHADOW_REACH)
        val frame = FrameLayout(context).apply {
            clipChildren = false
            clipToPadding = false
            setPadding(reach, reach, reach, reach)
        }
        val list = column().apply {
            background = Surface(
                density,
                palette.thick,
                Look.RADIUS_LG,
                outer = palette.stroke,
                shadows = palette.floatShadow,
            )
            val inner = px(Look.MENU_PADDING)
            setPadding(inner, inner, inner, inner)
        }
        frame.addView(list, FrameLayout.LayoutParams(px(Look.MENU_WIDTH), ViewGroup.LayoutParams.WRAP_CONTENT))
        val popup = PopupWindow(frame, ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT, true)
        popup.setBackgroundDrawable(ColorDrawable(Color.TRANSPARENT))
        popup.isOutsideTouchable = true
        popup.elevation = 0f
        frame.setOnClickListener { popup.dismiss() }
        list.isClickable = true
        for (entry in entries) {
            val ink = if (entry.danger) palette.dangerText else palette.t1
            val item = row(Look.MENU_GAP).apply {
                minimumHeight = px(Look.MENU_ITEM)
                setPaddingRelative(px(Look.MENU_ITEM_PADDING), 0, px(Look.MENU_ITEM_PADDING), 0)
                background = pressable(null, Look.RADIUS_MD)
                isClickable = true
                isFocusable = true
                contentDescription = context.getString(entry.label)
                addView(icon(entry.icon, if (entry.danger) palette.dangerText else palette.t2))
                addView(text(Look.TEXT, ink, entry.label), weighted())
                setOnClickListener {
                    popup.dismiss()
                    entry.chosen()
                }
            }
            list.addView(item, wide())
        }
        popup.showAsDropDown(anchor, reach, -reach + px(Look.SPACE_XS), Gravity.END)
    }

    fun confirm(title: CharSequence, message: Int, action: Int, onConfirm: () -> Unit) {
        val dialog = Dialog(context)
        dialog.requestWindowFeature(Window.FEATURE_NO_TITLE)
        val reach = px(MENU_SHADOW_REACH)
        val frame = FrameLayout(context).apply {
            clipChildren = false
            clipToPadding = false
            setPadding(reach, reach, reach, reach)
        }
        val body = column().apply {
            background = Surface(density, palette.thick, Look.RADIUS_XXL, outer = palette.stroke, shadows = palette.floatShadow)
        }
        body.addView(text(Look.SUB, palette.t1).apply {
            setText(title)
            Look.style(this, DIALOG_TITLE)
            setPaddingRelative(px(DIALOG_SIDE), px(Look.DIALOG_PADDING), px(DIALOG_SIDE), px(Look.SPACE_XS))
        }, wide())
        body.addView(text(Look.BODY, palette.t2, message).apply {
            setPaddingRelative(px(DIALOG_SIDE), px(DIALOG_BODY_TOP), px(DIALOG_SIDE), px(Look.SPACE_XS + Look.SPACE_XXS))
        }, wide())
        val actions = row(Look.SPACE_SM).apply {
            gravity = Gravity.END or Gravity.CENTER_VERTICAL
            setPaddingRelative(px(DIALOG_SIDE), px(DIALOG_BODY_TOP), px(DIALOG_SIDE), px(DIALOG_FOOT_BOTTOM))
        }
        actions.addView(button(ButtonKind.GHOST, R.string.action_cancel).apply {
            setOnClickListener { dialog.dismiss() }
        })
        actions.addView(button(ButtonKind.DANGER, action).apply {
            setOnClickListener {
                dialog.dismiss()
                onConfirm()
            }
        })
        body.addView(actions, wide())
        frame.addView(body, FrameLayout.LayoutParams(px(Look.DIALOG_WIDTH), ViewGroup.LayoutParams.WRAP_CONTENT))
        dialog.setContentView(frame)
        dialog.window?.setBackgroundDrawable(ColorDrawable(Color.TRANSPARENT))
        dialog.window?.setDimAmount(if (palette.dark) SCRIM_DARK else SCRIM_LIGHT)
        dialog.show()
    }

    private fun faceOf(kind: ButtonKind, size: ButtonSize): Drawable? = when (kind) {
        ButtonKind.GHOST -> null
        ButtonKind.PRIMARY -> Surface(
            density,
            palette.primary,
            size.radius,
            outer = palette.ring,
            glint = Glint(palette.glint, Look.GLINT_BUTTON_ANGLE, Look.GLINT_BUTTON_REACH),
            shadows = palette.primaryShadow,
        )
        ButtonKind.CONTROL, ButtonKind.DANGER -> Surface(
            density,
            palette.control,
            size.radius,
            outer = palette.ring,
            glint = Glint(palette.glint, Look.GLINT_BUTTON_ANGLE, Look.GLINT_BUTTON_REACH),
            shadows = palette.controlShadow,
        )
    }

    private fun inkOf(kind: ButtonKind): Int = when (kind) {
        ButtonKind.PRIMARY -> palette.accentText
        ButtonKind.CONTROL -> palette.t1
        ButtonKind.GHOST -> palette.t2
        ButtonKind.DANGER -> palette.dangerText
    }

    private companion object {
        const val SEGMENT_SHADOW_LIGHT = 0x1F141E32
        const val SEGMENT_RING_LIGHT = 0x12141E32
        const val SLIDER_TRACK = 4f
        const val SLIDER_KNOB = 16f
        const val SLIDER_KNOB_RING = 0x0F000000
        const val SLIDER_KNOB_SHADOW = 0x59000000
        const val MENU_SHADOW_REACH = 56f
        const val DIALOG_SIDE = 22f
        const val DIALOG_BODY_TOP = 14f
        const val DIALOG_FOOT_BOTTOM = 18f
        const val SCRIM_DARK = 0.48f
        const val SCRIM_LIGHT = 0.22f
        val DIALOG_TITLE = TextStyle(17f, 22f, 600)
    }
}

class SliderFill(private val accent: Int) : Drawable() {
    private val paint = Paint(Paint.ANTI_ALIAS_FLAG)
    private val rect = RectF()

    override fun onLevelChange(level: Int): Boolean {
        invalidateSelf()
        return true
    }

    override fun draw(canvas: Canvas) {
        val bounds = bounds
        val reach = bounds.width() * level / FULL_LEVEL.toFloat()
        if (reach <= 0f) {
            return
        }
        rect.set(bounds.left.toFloat(), bounds.top.toFloat(), bounds.left + reach, bounds.bottom.toFloat())
        paint.shader = android.graphics.LinearGradient(
            rect.left,
            0f,
            rect.right,
            0f,
            Look.alpha(accent, START_ALPHA),
            accent,
            android.graphics.Shader.TileMode.CLAMP,
        )
        val corner = rect.height() / 2
        canvas.drawRoundRect(rect, corner, corner, paint)
    }

    override fun setAlpha(alpha: Int) {
        paint.alpha = alpha
        invalidateSelf()
    }

    override fun setColorFilter(colorFilter: android.graphics.ColorFilter?) {
        paint.colorFilter = colorFilter
        invalidateSelf()
    }

    @Deprecated("Deprecated in Java")
    override fun getOpacity(): Int = android.graphics.PixelFormat.TRANSLUCENT

    private companion object {
        const val FULL_LEVEL = 10_000
        const val START_ALPHA = 0.7f
    }
}

class NavBar(private val ui: Ui, private val onPick: (Int) -> Unit) {
    class Entry(val icon: Int, val label: Int)

    val view: LinearLayout = ui.row().apply {
        gravity = Gravity.CENTER
        minimumHeight = ui.px(Look.NAV_HEIGHT)
        setPaddingRelative(0, 0, 0, ui.px(Look.NAV_BOTTOM))
    }

    private val items = ArrayList<Triple<LinearLayout, ImageView, TextView>>()

    fun add(entry: Entry) {
        val index = items.size
        val icon = ui.icon(entry.icon, ui.palette.t3, Look.ICON_NAV)
        val label = ui.text(Look.NAV, ui.palette.t3, entry.label).apply {
            gravity = Gravity.CENTER
            maxLines = 1
            ellipsize = TextUtils.TruncateAt.END
        }
        val item = ui.column(Look.NAV_GAP).apply {
            gravity = Gravity.CENTER
            isClickable = true
            isFocusable = true
            contentDescription = ui.context.getString(entry.label)
            minimumHeight = ui.px(Look.NAV_HEIGHT - Look.NAV_BOTTOM)
            background = ui.pressable(null, Look.RADIUS_LG)
            addView(icon)
            addView(label, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT,
                ViewGroup.LayoutParams.WRAP_CONTENT))
            setOnClickListener { onPick(index) }
        }
        view.addView(item, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
        items += Triple(item, icon, label)
    }

    fun select(selected: Int) {
        items.forEachIndexed { index, (item, icon, label) ->
            val on = index == selected
            item.isSelected = on
            val ink = if (on) ui.palette.accentText else ui.palette.t3
            icon.imageTintList = ColorStateList.valueOf(ink)
            label.setTextColor(ink)
        }
    }
}
