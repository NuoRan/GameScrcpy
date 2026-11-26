package com.gamescrcpy.companion

import android.animation.ValueAnimator
import android.content.Context
import android.content.res.Configuration
import android.graphics.Typeface
import android.os.Build
import android.util.TypedValue
import android.view.animation.PathInterpolator
import android.widget.TextView
import kotlin.math.roundToInt

enum class Hue(val fill: Int, val darkInk: Int, val lightInk: Int) {
    ORANGE(0x29FF7A45, 0xFFFF8A5B.toInt(), 0xFFC8501E.toInt()),
    AZURE(0x294C8DFF, 0xFF78A8FF.toInt(), 0xFF2F6BD9.toInt()),
    TEAL(0x262DD4BF, 0xFF4FD8C4.toInt(), 0xFF0F8A7A.toInt()),
    LIME(0x2984CC16, 0xFF9BD84A.toInt(), 0xFF4D7C0F.toInt()),
    ROSE(0x26F43F5E, 0xFFFF7088.toInt(), 0xFFC41D45.toInt()),
    AMBER(0x29F59E0B, 0xFFFFBE4D.toInt(), 0xFFA15C00.toInt()),
    VIOLET(0x2B8B5CF6, 0xFFA98BFF.toInt(), 0xFF6D3FE0.toInt()),
    DANGER(0x24FF5A5F, 0xFFFF6B70.toInt(), 0xFFC8323A.toInt()),
    SLATE(0, 0, 0),
    ACCENT(0, 0, 0),
}

enum class Tone { OK, WARN, BAD, INFO, ACCENT, IDLE }

data class Shadow(val color: Int, val dy: Float, val blur: Float, val spread: Float)

data class Palette(
    val dark: Boolean,
    val base: Int,
    val card: Int,
    val thick: Int,
    val control: Int,
    val primary: Int,
    val well: Int,
    val wellStroke: Int,
    val chip: Int,
    val thumb: Int,
    val glint: Int,
    val glintSoft: Int,
    val divider: Int,
    val stroke: Int,
    val strokeStrong: Int,
    val hover: Int,
    val press: Int,
    val selected: Int,
    val t1: Int,
    val t2: Int,
    val t3: Int,
    val t4: Int,
    val accent: Int,
    val accentText: Int,
    val onAccent: Int,
    val successText: Int,
    val warningText: Int,
    val dangerText: Int,
    val infoText: Int,
    val ring: Int,
    val scrim: Int,
    val cardShadow: List<Shadow>,
    val controlShadow: List<Shadow>,
    val floatShadow: List<Shadow>,
) {
    val primaryShadow: List<Shadow>
        get() = listOf(Shadow(Look.alpha(accent, if (dark) PRIMARY_GLOW_DARK else PRIMARY_GLOW_LIGHT), 6f, 16f, -10f)) +
            if (dark) controlShadow else emptyList()

    fun withAccent(rgb: Int): Palette {
        val opaque = Look.OPAQUE or (rgb and Look.RGB)
        return copy(accent = opaque, accentText = Look.accentText(opaque, dark))
    }

    fun ink(tone: Tone): Int = when (tone) {
        Tone.OK -> successText
        Tone.WARN -> warningText
        Tone.BAD -> dangerText
        Tone.INFO -> infoText
        Tone.ACCENT -> accentText
        Tone.IDLE -> t2
    }

    fun chipFill(tone: Tone): Int = when (tone) {
        Tone.OK -> Look.alpha(Look.SUCCESS, OK_FILL)
        Tone.WARN -> Look.alpha(Look.WARNING, WARN_FILL)
        Tone.BAD -> Look.alpha(Look.DANGER, BAD_FILL)
        Tone.INFO -> Look.alpha(Look.INFO, INFO_FILL)
        Tone.ACCENT -> Look.alpha(accent, ACCENT_FILL)
        Tone.IDLE -> chip
    }

    fun tileFill(hue: Hue): Int = when (hue) {
        Hue.SLATE -> chip
        Hue.ACCENT -> Look.alpha(accent, TILE_ACCENT_FILL)
        else -> hue.fill
    }

    fun tileInk(hue: Hue): Int = when (hue) {
        Hue.SLATE -> t2
        Hue.ACCENT -> accentText
        else -> if (dark) hue.darkInk else hue.lightInk
    }

    companion object {
        private const val PRIMARY_GLOW_DARK = 0.55f
        private const val PRIMARY_GLOW_LIGHT = 0.45f
        private const val OK_FILL = 0.13f
        private const val WARN_FILL = 0.14f
        private const val BAD_FILL = 0.13f
        private const val INFO_FILL = 0.13f
        private const val ACCENT_FILL = 0.14f
        private const val TILE_ACCENT_FILL = 0.15f

        fun night(): Palette = Palette(
            dark = true,
            base = 0xFF0B0C10.toInt(),
            card = 0x0DFFFFFF,
            thick = 0xE61E2028.toInt(),
            control = 0x11FFFFFF,
            primary = 0x17FFFFFF,
            well = 0x47000000,
            wellStroke = 0x12FFFFFF,
            chip = 0x12FFFFFF,
            thumb = 0x1FFFFFFF,
            glint = 0x26FFFFFF,
            glintSoft = 0x12FFFFFF,
            divider = 0x0FFFFFFF,
            stroke = 0x1AFFFFFF,
            strokeStrong = 0x29FFFFFF,
            hover = 0x0BFFFFFF,
            press = 0x14FFFFFF,
            selected = 0x13FFFFFF,
            t1 = 0xFFEDEFF3.toInt(),
            t2 = 0xFFB0B6C2.toInt(),
            t3 = 0xFF9EA4B0.toInt(),
            t4 = 0xFF5F6570.toInt(),
            accent = Look.EMBER,
            accentText = 0xFFFF7A4F.toInt(),
            onAccent = 0xFF0B0C0F.toInt(),
            successText = 0xFF3DDC97.toInt(),
            warningText = 0xFFFFB020.toInt(),
            dangerText = 0xFFFF6B70.toInt(),
            infoText = 0xFF6EA3FF.toInt(),
            ring = 0,
            scrim = 0x7A040508,
            cardShadow = emptyList(),
            controlShadow = listOf(Shadow(0x40000000, 1f, 2f, 0f)),
            floatShadow = listOf(Shadow(0xB3000000.toInt(), 22f, 48f, -16f), Shadow(0x80000000.toInt(), 4f, 14f, -6f)),
        )

        fun day(): Palette = Palette(
            dark = false,
            base = 0xFFE9ECF1.toInt(),
            card = 0xADFFFFFF.toInt(),
            thick = 0xF0FBFCFD.toInt(),
            control = 0xCCFFFFFF.toInt(),
            primary = 0xEBFFFFFF.toInt(),
            well = 0x0E141E32,
            wellStroke = 0x1A141E32,
            chip = 0x0F141E32,
            thumb = 0xFFFFFFFF.toInt(),
            glint = 0x00FFFFFF,
            glintSoft = 0x00FFFFFF,
            divider = 0x14141E32,
            stroke = 0x1F141E32,
            strokeStrong = 0x2E141E32,
            hover = 0x0A141E32,
            press = 0x12141E32,
            selected = 0x0F141E32,
            t1 = 0xFF111318.toInt(),
            t2 = 0xFF39404E.toInt(),
            t3 = 0xFF4C5361.toInt(),
            t4 = 0xFF9AA1AD.toInt(),
            accent = Look.EMBER,
            accentText = 0xFFC2461C.toInt(),
            onAccent = 0xFFFFFFFF.toInt(),
            successText = 0xFF12805C.toInt(),
            warningText = 0xFFA15C00.toInt(),
            dangerText = 0xFFC8323A.toInt(),
            infoText = 0xFF2F6BD9.toInt(),
            ring = 0x14141E32,
            scrim = 0x381C2030,
            cardShadow = listOf(Shadow(0x0F1E243C, 1f, 2f, 0f), Shadow(0x241E243C, 6f, 16f, -10f)),
            controlShadow = listOf(Shadow(0x141E243C, 1f, 2f, 0f)),
            floatShadow = listOf(Shadow(0x571E243C, 22f, 48f, -18f), Shadow(0x241E243C, 4f, 14f, -6f)),
        )
    }
}

class TextStyle(val size: Float, val line: Float, val weight: Int, val tracking: Float = 0f)

object Look {
    const val OPAQUE = 0xFF000000.toInt()
    const val RGB = 0xFFFFFF
    const val EMBER = 0xFFFF6B3D.toInt()
    const val TEAL = 0xFF22D3C5.toInt()
    const val AZURE = 0xFF4C8DFF.toInt()
    const val LIME = 0xFFB8F34A.toInt()
    const val ROSE = 0xFFFF4D8D.toInt()
    const val AMBER = 0xFFFFB020.toInt()
    const val SUCCESS = 0xFF3DDC97.toInt()
    const val WARNING = 0xFFFFB020.toInt()
    const val DANGER = 0xFFFF5A5F.toInt()
    const val INFO = 0xFF4C8DFF.toInt()
    const val WHITE = 0xFFFFFFFF.toInt()

    val TITLE = TextStyle(20f, 26f, 600)
    val SUB = TextStyle(16f, 22f, 500)
    val BODY = TextStyle(14f, 20f, 400)
    val LABEL = TextStyle(13f, 18f, 500)
    val TEXT = TextStyle(13f, 18f, 400)
    val CAP = TextStyle(12f, 16f, 400)
    val MICRO = TextStyle(11f, 14f, 600, 0.02f)
    val CHIP = TextStyle(11.5f, 14f, 500)
    val BUTTON = TextStyle(13f, 18f, 500)
    val BUTTON_SM = TextStyle(12.5f, 18f, 500)
    val BUTTON_XS = TextStyle(12f, 16f, 500)
    val SEGMENT = TextStyle(12f, 16f, 500)
    val NAV = TextStyle(10.5f, 14f, 400)

    const val SPACE_XXS = 2f
    const val SPACE_XS = 4f
    const val SPACE_SM = 8f
    const val SPACE_MD = 12f
    const val SPACE_LG = 16f
    const val SPACE_XL = 20f
    const val SPACE_XXL = 24f

    const val RADIUS_SM = 6f
    const val RADIUS_MD = 8f
    const val RADIUS_LG = 12f
    const val RADIUS_XL = 16f
    const val RADIUS_XXL = 20f

    const val STROKE = 1f
    const val ICON = 16f
    const val ICON_CHIP = 12f
    const val ICON_NAV = 20f

    const val PAGE_SIDE = 16f
    const val PAGE_TOP = 6f
    const val PAGE_GAP = 12f
    const val TITLE_TOP = 10f
    const val TITLE_SIDE = 4f
    const val GROUP_TOP = 6f
    const val NAV_HEIGHT = 70f
    const val NAV_BOTTOM = 8f
    const val NAV_GAP = 3f

    const val CARD_PADDING = 16f
    const val CARD_PADDING_TIGHT = 14f
    const val ROW_MIN = 52f
    const val ROW_TALL = 60f
    const val ROW_PADDING_V = 6f
    const val ROW_GAP = 12f
    const val PREVIEW_HEIGHT = 112f
    const val PREVIEW_DIM = 0x40000000
    const val FEATURE_HEAD_GAP = 10f
    const val OPTION_FIRST = 12f
    const val OPTION_NEXT = 10f
    const val SCAN_PADDING_V = 20f
    const val SCAN_PADDING_H = 18f
    const val SCAN_GAP = 10f

    const val TILE_SM = 26f
    const val TILE_SM_RADIUS = 7f
    const val TILE_SM_ICON = 14f
    const val TILE = 32f
    const val TILE_RADIUS = 9f
    const val TILE_ICON = 17f
    const val TILE_LG = 40f
    const val TILE_LG_RADIUS = 11f
    const val TILE_LG_ICON = 20f
    const val TILE_XL = 52f
    const val TILE_XL_RADIUS = 14f
    const val TILE_XL_ICON = 26f

    const val SWITCH_WIDTH = 36f
    const val SWITCH_HEIGHT = 20f
    const val SWITCH_KNOB = 14f
    const val SWITCH_INSET = 3f

    const val SEGMENT_PADDING = 2f
    const val SEGMENT_RADIUS = 9f
    const val SEGMENT_THUMB_RADIUS = 7f
    const val SEGMENT_HEIGHT = 24f
    const val SEGMENT_ITEM_PADDING = 9f
    const val SEGMENT_GAP = 6f

    const val CHIP_HEIGHT = 22f
    const val CHIP_PADDING = 8f
    const val CHIP_GAP = 5f

    const val BUTTON_HEIGHT = 32f
    const val BUTTON_PADDING = 14f
    const val BUTTON_GAP = 7f
    const val BUTTON_SM_HEIGHT = 28f
    const val BUTTON_SM_PADDING = 11f
    const val BUTTON_SM_GAP = 6f
    const val BUTTON_XS_HEIGHT = 24f
    const val BUTTON_XS_PADDING = 8f
    const val BUTTON_XS_GAP = 5f

    const val MENU_PADDING = 6f
    const val MENU_ITEM = 32f
    const val MENU_ITEM_PADDING = 10f
    const val MENU_GAP = 10f
    const val MENU_WIDTH = 200f

    const val DIALOG_WIDTH = 340f
    const val DIALOG_PADDING = 20f

    const val GLINT_CARD_ANGLE = 140f
    const val GLINT_CARD_REACH = 0.34f
    const val GLINT_BUTTON_ANGLE = 150f
    const val GLINT_BUTTON_REACH = 0.42f

    const val HINT_BAR_RADIUS = 14f
    const val HINT_BAR_PADDING_H = 10f
    const val HINT_BAR_PADDING_V = 6f
    const val HINT_BAR_GAP = 6f

    const val FAST = 120L
    const val BASE = 200L
    const val SLOW = 400L
    const val PAGE_SHIFT = 8f

    val standard = PathInterpolator(0.2f, 0f, 0f, 1f)
    val spring = PathInterpolator(0.34f, 1.36f, 0.64f, 1f)
    val exit = PathInterpolator(0.3f, 0f, 1f, 1f)

    private val accentTextsDark = mapOf(
        EMBER to 0xFFFF7A4F.toInt(),
        TEAL to 0xFF4FDDD1.toInt(),
        AZURE to 0xFF6EA3FF.toInt(),
        LIME to 0xFFC3F56A.toInt(),
        ROSE to 0xFFFF6E9F.toInt(),
        AMBER to 0xFFFFBE47.toInt(),
    )
    private val accentTextsLight = mapOf(
        EMBER to 0xFFC2461C.toInt(),
        TEAL to 0xFF0E7C74.toInt(),
        AZURE to 0xFF2F6BD9.toInt(),
        LIME to 0xFF4D7A0A.toInt(),
        ROSE to 0xFFC21F5B.toInt(),
        AMBER to 0xFFA15C00.toInt(),
    )
    private const val DARKEN = 0.62f

    fun dark(context: Context): Boolean {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.Q) {
            return true
        }
        val night = context.resources.configuration.uiMode and Configuration.UI_MODE_NIGHT_MASK
        return night != Configuration.UI_MODE_NIGHT_NO
    }

    fun palette(context: Context, accent: Int?): Palette {
        val base = if (dark(context)) Palette.night() else Palette.day()
        return if (accent == null) base else base.withAccent(accent)
    }

    fun reducedMotion(): Boolean = !ValueAnimator.areAnimatorsEnabled()

    fun alpha(color: Int, amount: Float): Int = ((amount * 255).roundToInt() shl 24) or (color and RGB)

    fun blend(from: Int, to: Int, amount: Float): Int {
        val t = amount.coerceIn(0f, 1f)
        fun channel(shift: Int): Int {
            val a = (from ushr shift) and 0xFF
            val b = (to ushr shift) and 0xFF
            return ((a + (b - a) * t).roundToInt() and 0xFF) shl shift
        }
        return channel(24) or channel(16) or channel(8) or channel(0)
    }

    fun accentText(accent: Int, dark: Boolean): Int {
        val opaque = OPAQUE or (accent and RGB)
        return if (dark) {
            accentTextsDark[opaque] ?: opaque
        } else {
            accentTextsLight[opaque] ?: blend(opaque, OPAQUE, 1f - DARKEN)
        }
    }

    fun dp(context: Context, value: Float): Float =
        TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, value, context.resources.displayMetrics)

    fun px(context: Context, value: Float): Int = dp(context, value).roundToInt()

    fun style(view: TextView, style: TextStyle) {
        view.setTextSize(TypedValue.COMPLEX_UNIT_SP, style.size)
        view.typeface = Typeface.create(Typeface.DEFAULT, style.weight, false)
        view.letterSpacing = style.tracking
        view.setLineHeight(
            TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_SP, style.line, view.resources.displayMetrics)
                .roundToInt(),
        )
        view.includeFontPadding = false
    }
}
