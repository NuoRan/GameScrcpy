package com.gamescrcpy.companion

import android.content.Context
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Path
import android.util.AttributeSet
import android.view.View
import kotlin.math.ceil

class CursorView @JvmOverloads constructor(context: Context, attrs: AttributeSet? = null) : View(context, attrs) {
    private val density = resources.displayMetrics.density
    var tipX = 0f
        private set
    var tipY = 0f
        private set
    private var size = CursorSize.MEDIUM
    private var style = CursorStyle.ARROW
    private var extent = 0f
    private val shape = Path()
    private val fill = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.FILL }
    private val outline = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeJoin = Paint.Join.ROUND
    }

    init {
        build()
        visibility = INVISIBLE
        importantForAccessibility = IMPORTANT_FOR_ACCESSIBILITY_NO
    }

    fun setLook(size: CursorSize, style: CursorStyle) {
        if (size == this.size && style == this.style) {
            return
        }
        this.size = size
        this.style = style
        build()
        requestLayout()
        invalidate()
    }

    override fun onMeasure(widthMeasureSpec: Int, heightMeasureSpec: Int) {
        val side = ceil(extent).toInt()
        setMeasuredDimension(side, side)
    }

    override fun onDraw(canvas: Canvas) {
        canvas.drawPath(shape, fill)
        canvas.drawPath(shape, outline)
    }

    private fun build() {
        shape.reset()
        if (style == CursorStyle.DOT) {
            val radius = DOT_DIAMETER * size.scale * density / 2
            val ring = DOT_RING * density
            extent = 2 * (radius + ring)
            tipX = radius + ring
            tipY = tipX
            shape.addCircle(tipX, tipY, radius + ring / 2, Path.Direction.CW)
            fill.color = DOT_FILL
            outline.color = DOT_RING_COLOR
            outline.strokeWidth = ring
        } else {
            extent = ARROW_BOX * size.scale * density
            val unit = extent / BOX_UNITS
            shape.moveTo(ARROW[0] * unit, ARROW[1] * unit)
            for (i in 2 until ARROW.size step 2) {
                shape.lineTo(ARROW[i] * unit, ARROW[i + 1] * unit)
            }
            shape.close()
            tipX = ARROW[0] * unit
            tipY = ARROW[1] * unit
            fill.color = ARROW_FILL
            outline.color = ARROW_LINE
            outline.strokeWidth = ARROW_STROKE * unit
        }
        pivotX = tipX
        pivotY = tipY
    }

    private companion object {
        const val BOX_UNITS = 24f
        const val ARROW_BOX = 20.8f
        const val ARROW_STROKE = 1.6f
        const val ARROW_FILL = 0xFFFFFFFF.toInt()
        const val ARROW_LINE = 0xFF111111.toInt()
        const val DOT_DIAMETER = 12.8f
        const val DOT_RING = 2f
        const val DOT_FILL = 0xEBFFFFFF.toInt()
        const val DOT_RING_COLOR = 0xCC111111.toInt()
        val ARROW = floatArrayOf(5f, 3f, 19f, 11f, 12.8f, 12.8f, 10f, 19f)
    }
}
