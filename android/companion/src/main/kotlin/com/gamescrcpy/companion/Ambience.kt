package com.gamescrcpy.companion

import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Rect
import android.os.SystemClock
import android.view.Choreographer
import android.view.View
import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.exp
import kotlin.math.max
import kotlin.math.roundToInt
import kotlin.math.sin
import kotlin.random.Random

enum class AmbientStyle { BLUE, NEUTRAL }

class BlobSpec(val color: Int, val alpha: Double, val rx: Double, val ry: Double)

class AmbientPalette(val base: Int, val blobs: List<BlobSpec>)

class AmbientShade(val color: Int, val stops: List<Pair<Double, Double>>)

class Blob(
    val color: DoubleArray,
    val alpha: Double,
    val rx: Double,
    val ry: Double,
    val angle: Double,
    val spin: Double,
    val cx: Double,
    val cy: Double,
    val ax: Double,
    val ay: Double,
    val tx: Double,
    val ty: Double,
    val px: Double,
    val py: Double,
    val ar: Double,
    val tr: Double,
    val pr: Double,
    val ab: Double,
    val tb: Double,
    val pb: Double,
)

class PlacedBlob(
    val x: Double,
    val y: Double,
    val rx: Double,
    val ry: Double,
    val cos: Double,
    val sin: Double,
    val a: Double,
    val color: DoubleArray,
)

class AmbientScene(val base: DoubleArray, val blobs: List<Blob>, val shade: AmbientShade?) {
    val shadeColor: DoubleArray? = shade?.let { Ambience.rgb(it.color) }
}

object Ambience {
    val BLUE = AmbientPalette(
        0x9AC5E7,
        listOf(
            BlobSpec(0x004AFF, 0.9993, 0.3445, 0.4730),
            BlobSpec(0x000144, 0.9989, 0.2488, 0.3166),
            BlobSpec(0x55B0F5, 0.9000, 0.4467, 0.1738),
            BlobSpec(0x005EFF, 0.9996, 0.2058, 0.4153),
            BlobSpec(0x0037C0, 0.9999, 0.1837, 0.3060),
            BlobSpec(0x0042FF, 0.9956, 0.2188, 0.4386),
        ),
    )
    val NEUTRAL_DARK = AmbientPalette(
        0x0E0F13,
        listOf(
            BlobSpec(0x1B1E26, 0.6247, 0.8332, 0.4758),
            BlobSpec(0x7683A5, 0.3068, 0.5480, 0.2845),
            BlobSpec(0x7683A5, 0.2000, 0.4000, 0.2500),
            BlobSpec(0xFF7948, 0.1000, 0.4163, 0.3353),
        ),
    )
    val NEUTRAL_LIGHT = AmbientPalette(
        0xE1E5EC,
        listOf(
            BlobSpec(0xF1F3F6, 0.6545, 0.6994, 0.4818),
            BlobSpec(0xFFFFFF, 0.9003, 0.5430, 0.3589),
            BlobSpec(0xFFFFFF, 0.6000, 0.4000, 0.2800),
            BlobSpec(0xFFA47F, 0.2000, 0.4645, 0.3708),
        ),
    )
    val SHADE_DARK = AmbientShade(0x0A0B0F, listOf(0.0 to 0.68, 0.5 to 0.65, 1.0 to 0.72))
    val SHADE_LIGHT = AmbientShade(0xF0F3F8, listOf(0.0 to 0.66, 0.5 to 0.60, 1.0 to 0.70))

    private const val FULL = 4294967296.0
    private const val STEP = 0x6D2B79F5
    private const val OPAQUE = 0xFF000000.toInt()

    fun rgb(color: Int): DoubleArray = doubleArrayOf(
        ((color shr 16) and 0xFF) / 255.0,
        ((color shr 8) and 0xFF) / 255.0,
        (color and 0xFF) / 255.0,
    )

    fun mulberry32(seed: Int): () -> Double {
        var a = seed
        return {
            a += STEP
            var t = (a xor (a ushr 15)) * (1 or a)
            t = (t + (t xor (t ushr 7)) * (61 or t)) xor t
            ((t xor (t ushr 14)).toLong() and 0xFFFFFFFFL).toDouble() / FULL
        }
    }

    fun scene(dark: Boolean, style: AmbientStyle, seed: Int): AmbientScene {
        val palette = when {
            style == AmbientStyle.BLUE -> BLUE
            dark -> NEUTRAL_DARK
            else -> NEUTRAL_LIGHT
        }
        val next = mulberry32(seed)
        val blobs = palette.blobs.map { spec ->
            val size = 0.8 + 0.4 * next()
            Blob(
                color = rgb(spec.color),
                alpha = spec.alpha,
                rx = spec.rx * size,
                ry = spec.ry * size,
                angle = 180 * next(),
                spin = (2 * next() - 1) * 4,
                cx = 0.2 + 0.6 * next(),
                cy = 0.2 + 0.6 * next(),
                ax = 0.25 + 0.2 * next(),
                ay = 0.25 + 0.2 * next(),
                tx = 30 + 40 * next(),
                ty = 30 + 40 * next(),
                px = 2 * PI * next(),
                py = 2 * PI * next(),
                ar = 0.12 + 0.08 * next(),
                tr = 8 + 6 * next(),
                pr = 2 * PI * next(),
                ab = 0.2 + 0.15 * next(),
                tb = 9 + 6 * next(),
                pb = 2 * PI * next(),
            )
        }
        val shade = when {
            style == AmbientStyle.NEUTRAL -> null
            dark -> SHADE_DARK
            else -> SHADE_LIGHT
        }
        return AmbientScene(rgb(palette.base), blobs, shade)
    }

    fun blobsAt(scene: AmbientScene, t: Double): List<PlacedBlob> {
        val w = 2 * PI * t
        return scene.blobs.map { b ->
            val k = 1 + b.ar * sin(w / b.tr + b.pr)
            val th = (b.angle + b.spin * t) * PI / 180
            PlacedBlob(
                x = b.cx + b.ax * sin(w / b.tx + b.px),
                y = b.cy + b.ay * sin(w / b.ty + b.py),
                rx = b.rx * k,
                ry = b.ry * k,
                cos = cos(th),
                sin = sin(th),
                a = b.alpha * (1 - b.ab * (0.5 - 0.5 * sin(w / b.tb + b.pb))),
                color = b.color,
            )
        }
    }

    fun shadeAt(stops: List<Pair<Double, Double>>, y: Double): Double {
        for (k in 1 until stops.size) {
            if (y <= stops[k].first || k == stops.size - 1) {
                val f = ((y - stops[k - 1].first) / (stops[k].first - stops[k - 1].first)).coerceIn(0.0, 1.0)
                return stops[k - 1].second + (stops[k].second - stops[k - 1].second) * f
            }
        }
        return 0.0
    }

    fun colorAt(scene: AmbientScene, blobs: List<PlacedBlob>, x: Double, y: Double, aspect: Double): DoubleArray {
        val wide = x * aspect
        var r = scene.base[0]
        var g = scene.base[1]
        var b = scene.base[2]
        for (o in blobs) {
            val dx = wide - o.x * aspect
            val dy = y - o.y
            val u = (dx * o.cos + dy * o.sin) / o.rx
            val v = (-dx * o.sin + dy * o.cos) / o.ry
            val a = o.a * exp(-(u * u + v * v))
            r += (o.color[0] - r) * a
            g += (o.color[1] - g) * a
            b += (o.color[2] - b) * a
        }
        val shade = scene.shade
        val tone = scene.shadeColor
        if (shade != null && tone != null) {
            val s = shadeAt(shade.stops, y)
            r += (tone[0] - r) * s
            g += (tone[1] - g) * s
            b += (tone[2] - b) * s
        }
        return doubleArrayOf(r, g, b)
    }

    fun paint(scene: AmbientScene, t: Double, width: Int, height: Int, aspect: Double, into: IntArray) {
        val blobs = blobsAt(scene, t)
        val shade = scene.shade
        val tone = scene.shadeColor
        for (row in 0 until height) {
            val y = (row + 0.5) / height
            val s = if (shade != null) shadeAt(shade.stops, y) else 0.0
            for (column in 0 until width) {
                val wide = (column + 0.5) / width * aspect
                var r = scene.base[0]
                var g = scene.base[1]
                var b = scene.base[2]
                for (o in blobs) {
                    val dx = wide - o.x * aspect
                    val dy = y - o.y
                    val u = (dx * o.cos + dy * o.sin) / o.rx
                    val v = (-dx * o.sin + dy * o.cos) / o.ry
                    val a = o.a * exp(-(u * u + v * v))
                    r += (o.color[0] - r) * a
                    g += (o.color[1] - g) * a
                    b += (o.color[2] - b) * a
                }
                if (tone != null) {
                    r += (tone[0] - r) * s
                    g += (tone[1] - g) * s
                    b += (tone[2] - b) * s
                }
                into[row * width + column] = OPAQUE or (channel(r) shl 16) or (channel(g) shl 8) or channel(b)
            }
        }
    }

    fun channel(value: Double): Int = (value * 255 + 0.5).toInt().coerceIn(0, 255)
}

object AmbientClock {
    val seed: Int = Random.nextInt()
    private val start = SystemClock.uptimeMillis()

    fun seconds(now: Long): Double = (now - start) / MILLIS_PER_SECOND

    private const val MILLIS_PER_SECOND = 1000.0
}

class AmbientView(context: Context) : View(context), Choreographer.FrameCallback {
    var dark: Boolean = true
        set(value) {
            if (field != value) {
                field = value
                scene = Ambience.scene(value, AmbientStyle.BLUE, AmbientClock.seed)
                render(SystemClock.uptimeMillis())
            }
        }
    private var scene = Ambience.scene(dark, AmbientStyle.BLUE, AmbientClock.seed)
    private val density = resources.displayMetrics.density
    private val filter = Paint(Paint.FILTER_BITMAP_FLAG)
    private val target = Rect()
    private var bitmap: Bitmap? = null
    private var pixels = IntArray(0)
    private var painted = Long.MIN_VALUE
    private var running = false
    private var shown = false

    init {
        importantForAccessibility = IMPORTANT_FOR_ACCESSIBILITY_NO
    }

    override fun onAttachedToWindow() {
        super.onAttachedToWindow()
        shown = windowVisibility == VISIBLE
        update()
    }

    override fun onDetachedFromWindow() {
        shown = false
        update()
        super.onDetachedFromWindow()
    }

    override fun onWindowVisibilityChanged(visibility: Int) {
        super.onWindowVisibilityChanged(visibility)
        shown = visibility == VISIBLE && isAttachedToWindow
        update()
    }

    override fun onSizeChanged(w: Int, h: Int, oldw: Int, oldh: Int) {
        super.onSizeChanged(w, h, oldw, oldh)
        bitmap = null
        render(SystemClock.uptimeMillis())
    }

    override fun doFrame(frameTimeNanos: Long) {
        running = false
        val now = SystemClock.uptimeMillis()
        if (now - painted >= FRAME_MILLIS) {
            render(now)
        }
        update()
    }

    override fun onDraw(canvas: Canvas) {
        val image = bitmap ?: return
        target.set(0, 0, width, height)
        canvas.drawBitmap(image, null, target, filter)
    }

    private fun update() {
        val wanted = shown && !Look.reducedMotion()
        if (wanted && !running) {
            running = true
            Choreographer.getInstance().postFrameCallback(this)
        } else if (!wanted && running) {
            running = false
            Choreographer.getInstance().removeFrameCallback(this)
        }
    }

    private fun render(now: Long) {
        if (width <= 0 || height <= 0) {
            return
        }
        val still = Look.reducedMotion()
        val scale = if (still) STILL_SCALE else MOVING_SCALE
        val w = max(2, (width / density * scale).roundToInt())
        val h = max(2, (height / density * scale).roundToInt())
        var image = bitmap
        if (image == null || image.width != w || image.height != h) {
            image = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888)
            bitmap = image
            pixels = IntArray(w * h)
        }
        val t = if (still) 0.0 else AmbientClock.seconds(now)
        Ambience.paint(scene, t, w, h, width.toDouble() / height, pixels)
        image.setPixels(pixels, 0, w, 0, 0, w, h)
        painted = now
        invalidate()
    }

    private companion object {
        const val FRAME_MILLIS = 33L
        const val STILL_SCALE = 0.25f
        const val MOVING_SCALE = 0.125f
    }
}
