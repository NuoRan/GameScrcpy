package com.gamescrcpy.companion

import org.junit.jupiter.api.Assertions.assertArrayEquals
import org.junit.jupiter.api.Assertions.assertEquals
import org.junit.jupiter.api.Assertions.assertNotEquals
import org.junit.jupiter.api.Assertions.assertNotNull
import org.junit.jupiter.api.Assertions.assertNull
import org.junit.jupiter.api.Assertions.assertTrue
import org.junit.jupiter.api.Test
import kotlin.math.PI

class AmbienceTest {

    @Test
    fun theRandomNumbersAreTheOnesTheDesktopAndTheMockupsDraw() {
        assertDraws(1, 0.6270739405881613, 0.002735721180215478, 0.5274470399599522, 0.9810509674716741)
        assertDraws(0, 0.26642920868471265, 0.0003297457005828619, 0.2232720274478197, 0.1462021479383111)
        assertDraws(-1, 0.8964226141106337, 0.189478256739676, 0.7156526781618595, 0.9440599093213677)
        assertDraws(123456789, 0.2577907438389957, 0.9707721115555614, 0.7853280142880976, 0.20616457983851433)
    }

    @Test
    fun aSeedAlwaysGivesTheSameScene() {
        val first = Ambience.scene(dark = true, style = AmbientStyle.BLUE, seed = 7)
        val again = Ambience.scene(dark = true, style = AmbientStyle.BLUE, seed = 7)
        val other = Ambience.scene(dark = true, style = AmbientStyle.BLUE, seed = 8)
        assertEquals(6, first.blobs.size)
        for (index in first.blobs.indices) {
            assertEquals(first.blobs[index].cx, again.blobs[index].cx, 0.0)
            assertEquals(first.blobs[index].angle, again.blobs[index].angle, 0.0)
            assertEquals(first.blobs[index].pb, again.blobs[index].pb, 0.0)
        }
        assertNotEquals(first.blobs[0].cx, other.blobs[0].cx)
    }

    @Test
    fun theFirstBlobTakesItsNumbersInTheMockupsOrder() {
        val next = Ambience.mulberry32(42)
        val size = 0.8 + 0.4 * next()
        val angle = 180 * next()
        val spin = (2 * next() - 1) * 4
        val cx = 0.2 + 0.6 * next()
        val blob = Ambience.scene(dark = false, style = AmbientStyle.BLUE, seed = 42).blobs[0]
        assertEquals(0.3445 * size, blob.rx, 1e-12)
        assertEquals(0.4730 * size, blob.ry, 1e-12)
        assertEquals(angle, blob.angle, 1e-12)
        assertEquals(spin, blob.spin, 1e-12)
        assertEquals(cx, blob.cx, 1e-12)
    }

    @Test
    fun theBlueStyleIsShadedByTheThemeAndTheNeutralOneIsNot() {
        val dark = Ambience.scene(dark = true, style = AmbientStyle.BLUE, seed = 1)
        val light = Ambience.scene(dark = false, style = AmbientStyle.BLUE, seed = 1)
        val neutral = Ambience.scene(dark = true, style = AmbientStyle.NEUTRAL, seed = 1)
        assertNotNull(dark.shade)
        assertEquals(0x0A0B0F, dark.shade?.color)
        assertEquals(0xF0F3F8, light.shade?.color)
        assertNull(neutral.shade)
        assertEquals(4, neutral.blobs.size)
        assertArrayEquals(Ambience.rgb(0x0E0F13), neutral.base, 0.0)
        assertArrayEquals(Ambience.rgb(0x9AC5E7), dark.base, 0.0)
    }

    @Test
    fun theShadeFollowsItsStopsDownTheScreen() {
        val stops = Ambience.SHADE_DARK.stops
        assertEquals(0.68, Ambience.shadeAt(stops, 0.0), 1e-12)
        assertEquals(0.665, Ambience.shadeAt(stops, 0.25), 1e-12)
        assertEquals(0.65, Ambience.shadeAt(stops, 0.5), 1e-12)
        assertEquals(0.685, Ambience.shadeAt(stops, 0.75), 1e-12)
        assertEquals(0.72, Ambience.shadeAt(stops, 1.0), 1e-12)
    }

    @Test
    fun theBlobsDriftTurnAndBreatheOverTime() {
        val scene = Ambience.scene(dark = true, style = AmbientStyle.BLUE, seed = 3)
        val start = Ambience.blobsAt(scene, 0.0)
        val later = Ambience.blobsAt(scene, 10.0)
        val blob = scene.blobs[0]
        assertEquals(blob.cx + blob.ax * kotlin.math.sin(blob.px), start[0].x, 1e-12)
        assertEquals(kotlin.math.cos(blob.angle * PI / 180), start[0].cos, 1e-12)
        assertNotEquals(start[0].x, later[0].x)
        assertNotEquals(start[0].cos, later[0].cos)
        assertTrue(later.all { it.a > 0 && it.a <= 1 })
    }

    @Test
    fun thePaintedPixelsAreTheComputedColours() {
        val scene = Ambience.scene(dark = true, style = AmbientStyle.BLUE, seed = 5)
        val width = 6
        val height = 4
        val pixels = IntArray(width * height)
        val aspect = 0.5
        Ambience.paint(scene, 2.5, width, height, aspect, pixels)
        val blobs = Ambience.blobsAt(scene, 2.5)
        for (row in 0 until height) {
            for (column in 0 until width) {
                val c = Ambience.colorAt(scene, blobs, (column + 0.5) / width, (row + 0.5) / height, aspect)
                val expected = (0xFF shl 24) or (Ambience.channel(c[0]) shl 16) or (Ambience.channel(c[1]) shl 8) or
                    Ambience.channel(c[2])
                assertEquals(expected, pixels[row * width + column])
            }
        }
    }

    private fun assertDraws(seed: Int, vararg expected: Double) {
        val next = Ambience.mulberry32(seed)
        for (value in expected) {
            assertEquals(value, next(), 0.0)
        }
    }
}
