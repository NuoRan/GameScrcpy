package com.gamescrcpy.companion

import android.graphics.Bitmap
import android.graphics.BlurMaskFilter
import android.graphics.Canvas
import android.graphics.ColorFilter
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.Path
import android.graphics.PixelFormat
import android.graphics.PorterDuff
import android.graphics.PorterDuffXfermode
import android.graphics.Rect
import android.graphics.RectF
import android.graphics.Shader
import android.graphics.drawable.Drawable
import kotlin.math.abs
import kotlin.math.ceil
import kotlin.math.cos
import kotlin.math.max
import kotlin.math.min
import kotlin.math.sin

class Glint(val color: Int, val angle: Float, val reach: Float)

class Surface(
    private val density: Float,
    private val fill: Int,
    private val radius: Float,
    private val pill: Boolean = false,
    private val inner: Int = 0,
    private val outer: Int = 0,
    private val topLight: Int = 0,
    private val glint: Glint? = null,
    private val shadows: List<Shadow> = emptyList(),
    private val size: Float = 0f,
) : Drawable() {
    private val face = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.FILL }
    private val line = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeWidth = density
    }
    private val shine = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeWidth = density
    }
    private val box = RectF()
    private val edge = RectF()
    private val path = Path()
    private val shifted = Path()
    private var shadowImage: Bitmap? = null
    private var shadowReach = 0
    private var shadowSize = Rect()
    private var alphaLevel = FULL_ALPHA

    override fun onBoundsChange(bounds: Rect) {
        super.onBoundsChange(bounds)
        shadowImage = null
        glint?.let { shine.shader = gradient(bounds, it) }
    }

    override fun draw(canvas: Canvas) {
        val bounds = bounds
        if (bounds.isEmpty) {
            return
        }
        box.set(bounds)
        val corner = cornerOf(box)
        if (shadows.isNotEmpty()) {
            val image = shadowImage ?: buildShadows(bounds, corner).also { shadowImage = it }
            canvas.drawBitmap(image, (bounds.left - shadowReach).toFloat(), (bounds.top - shadowReach).toFloat(), null)
        }
        if (outer != 0) {
            line.color = outer
            val half = density / 2
            edge.set(box.left - half, box.top - half, box.right + half, box.bottom + half)
            canvas.drawRoundRect(edge, corner + half, corner + half, line)
        }
        face.color = fill
        face.alpha = (face.alpha * alphaLevel) / FULL_ALPHA
        canvas.drawRoundRect(box, corner, corner, face)
        if (topLight != 0) {
            path.reset()
            path.addRoundRect(box, corner, corner, Path.Direction.CW)
            shifted.reset()
            shifted.addRoundRect(box, corner, corner, Path.Direction.CW)
            shifted.offset(0f, density)
            path.op(shifted, Path.Op.DIFFERENCE)
            face.color = topLight
            canvas.drawPath(path, face)
        }
        if (inner != 0) {
            line.color = inner
            val half = density / 2
            edge.set(box.left + half, box.top + half, box.right - half, box.bottom - half)
            canvas.drawRoundRect(edge, max(0f, corner - half), max(0f, corner - half), line)
        }
        if (glint != null && (glint.color ushr 24) != 0) {
            val half = density / 2
            edge.set(box.left + half, box.top + half, box.right - half, box.bottom - half)
            canvas.drawRoundRect(edge, max(0f, corner - half), max(0f, corner - half), shine)
        }
    }

    override fun setAlpha(alpha: Int) {
        alphaLevel = alpha
        invalidateSelf()
    }

    override fun setColorFilter(colorFilter: ColorFilter?) {
        face.colorFilter = colorFilter
        invalidateSelf()
    }

    @Deprecated("Deprecated in Java")
    override fun getOpacity(): Int = PixelFormat.TRANSLUCENT

    override fun getIntrinsicWidth(): Int = if (size > 0f) Math.round(size * density) else -1

    override fun getIntrinsicHeight(): Int = if (size > 0f) Math.round(size * density) else -1

    private fun cornerOf(rect: RectF): Float =
        if (pill) min(rect.width(), rect.height()) / 2 else min(radius * density, min(rect.width(), rect.height()) / 2)

    private fun buildShadows(bounds: Rect, corner: Float): Bitmap {
        val reach = shadows.maxOf { abs(it.dy) + it.blur + max(0f, it.spread) } * density
        shadowReach = ceil(reach).toInt()
        shadowSize.set(0, 0, bounds.width() + 2 * shadowReach, bounds.height() + 2 * shadowReach)
        val image = Bitmap.createBitmap(shadowSize.width(), shadowSize.height(), Bitmap.Config.ARGB_8888)
        val canvas = Canvas(image)
        val origin = shadowReach.toFloat()
        val paint = Paint(Paint.ANTI_ALIAS_FLAG)
        for (shadow in shadows) {
            paint.color = shadow.color
            val sigma = shadow.blur * density / 2
            paint.maskFilter = if (sigma > MIN_SIGMA) {
                BlurMaskFilter((sigma - SIGMA_BIAS) / SIGMA_SCALE, BlurMaskFilter.Blur.NORMAL)
            } else {
                null
            }
            val spread = shadow.spread * density
            edge.set(
                origin - spread,
                origin - spread + shadow.dy * density,
                origin + bounds.width() + spread,
                origin + bounds.height() + spread + shadow.dy * density,
            )
            val shape = max(0f, corner + spread)
            if (edge.width() > 0 && edge.height() > 0) {
                canvas.drawRoundRect(edge, shape, shape, paint)
            }
        }
        val clear = Paint(Paint.ANTI_ALIAS_FLAG).apply { xfermode = PorterDuffXfermode(PorterDuff.Mode.CLEAR) }
        edge.set(origin, origin, origin + bounds.width(), origin + bounds.height())
        canvas.drawRoundRect(edge, corner, corner, clear)
        return image
    }

    private fun gradient(bounds: Rect, glint: Glint): Shader {
        val angle = Math.toRadians(glint.angle.toDouble())
        val dx = sin(angle).toFloat()
        val dy = -cos(angle).toFloat()
        val w = bounds.width().toFloat()
        val h = bounds.height().toFloat()
        val length = abs(w * dx) + abs(h * dy)
        val cx = bounds.exactCenterX()
        val cy = bounds.exactCenterY()
        return LinearGradient(
            cx - dx * length / 2,
            cy - dy * length / 2,
            cx + dx * length / 2,
            cy + dy * length / 2,
            intArrayOf(glint.color, glint.color and Look.RGB),
            floatArrayOf(0f, glint.reach),
            Shader.TileMode.CLAMP,
        )
    }

    private companion object {
        const val FULL_ALPHA = 255
        const val MIN_SIGMA = 0.5f
        const val SIGMA_BIAS = 0.5f
        const val SIGMA_SCALE = 0.57735f
    }
}
