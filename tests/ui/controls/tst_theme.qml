import QtQuick
import QtTest
import GameScrcpy.Theme

TestCase {
    name: "ThemePalette"

    function init() {
        failOnWarning(/.?/)
    }

    function cleanup() {
        Theme.palette = {}
        Theme.dark = true
    }

    function test_paletteOverridesTheTokensOfTheCurrentMode() {
        Theme.dark = true
        const original = Theme.colors.bgBase
        Theme.palette = { dark: { bgBase: "#102030" }, light: { bgBase: "#F0E0D0" } }
        verify(Qt.colorEqual(Theme.colors.bgBase, "#102030"))
        Theme.dark = false
        verify(Qt.colorEqual(Theme.colors.bgBase, "#F0E0D0"))
        Theme.palette = {}
        Theme.dark = true
        verify(Qt.colorEqual(Theme.colors.bgBase, original))
    }

    function test_derivedTokensFollowAnOverriddenBase() {
        Theme.palette = { dark: { bgElevated: "#204060" } }
        verify(Qt.colorEqual(Theme.colors.bgFrosted, Qt.rgba(0x20 / 255, 0x40 / 255, 0x60 / 255, 0xE6 / 255)))
    }

    function test_unknownTokenNamesAreIgnored() {
        Theme.palette = { dark: { notAToken: "#FFFFFF" } }
        verify(Qt.colorEqual(Theme.colors.bgBase, "#0B0C10"))
    }

    function test_R12_mediumStylesUseTheSemiboldInstanceTheDesignShows_data() {
        return ["sub", "label", "labelLarge", "smallMedium", "capMedium", "tinyMedium", "elevenMedium", "rowTitle"]
            .map(name => ({ tag: name, style: Theme.type[name] }))
    }

    function test_R12_mediumStylesUseTheSemiboldInstanceTheDesignShows(data) {
        compare(data.style.weight, Font.DemiBold)
        compare(data.style.font.weight, Font.DemiBold)
    }

    function test_everyTextStyleIsDrawnAtAWholePixelSize_data() {
        return [
            { tag: "text13", style: Theme.type.text13, percent: 0 },
            { tag: "cap", style: Theme.type.cap, percent: 0 },
            { tag: "micro", style: Theme.type.micro, percent: 0 },
            { tag: "small", style: Theme.type.small, percent: 100 * 12.5 / 13 },
            { tag: "tiny", style: Theme.type.tiny, percent: 100 * 11.5 / 12 },
            { tag: "mark", style: Theme.type.mark, percent: 100 * 10.5 / 11 }
        ]
    }

    function test_everyTextStyleIsDrawnAtAWholePixelSize(data) {
        compare(data.style.font.pixelSize, Math.round(data.style.size))
        compare(data.style.figures.pixelSize, Math.round(data.style.size))
        compare(data.style.font.weight, data.style.weight)
        fuzzyCompare(data.style.font.letterSpacing, data.percent > 0 ? data.percent : data.style.tracking, 1 / 64)
    }

    TextMetrics {
        id: base

        font: Theme.type.cap.font
        text: "已用于全局搜索 Pixel 8"
    }

    TextMetrics {
        id: probe

        text: base.text
    }

    function test_aHalfPixelStyleIsAsWideAsItsSizeAsksFor_data() {
        return [
            { tag: "text13", style: Theme.type.text13 },
            { tag: "small", style: Theme.type.small },
            { tag: "tiny", style: Theme.type.tiny },
            { tag: "mark", style: Theme.type.mark }
        ]
    }

    function test_aHalfPixelStyleIsAsWideAsItsSizeAsksFor(data) {
        probe.font = data.style.font
        fuzzyCompare(probe.advanceWidth, base.advanceWidth * data.style.size / Theme.type.cap.size, 0.25)
    }
}
