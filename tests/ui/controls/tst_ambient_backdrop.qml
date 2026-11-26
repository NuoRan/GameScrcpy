import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.Controls

import "../../../src/ui/controls/Ambience.js" as Ambience

Item {
    id: root

    width: 480
    height: 320

    AmbientBackdrop {
        id: backdrop

        anchors.fill: parent
    }

    TestCase {
        name: "AmbientBackdrop"
        when: windowShown

        readonly property url picture: Qt.resolvedUrl("../../data/scripts/sleep-find/res/coin.png")
        readonly property url other: Qt.resolvedUrl("../../data/scripts/sleep-find/res/playing.png")

        function init() {
            failOnWarning(/.?/)
        }

        function cleanup() {
            Theme.reducedTransparency = false
            Theme.reducedMotion = false
            Theme.dark = true
            backdrop.kind = "studio"
            backdrop.source = ""
            backdrop.brightest = -1
        }

        function plates() {
            return backdrop.plates
        }

        function shownPlate() {
            return backdrop.plates.find(plate => plate.shown) ?? null
        }

        function test_studioLightIsDrawnWithoutAPicture() {
            verify(!backdrop.pictured)
            tryVerify(() => plates().every(plate => !plate.visible))
            verify(!backdrop.showing)
        }

        function test_aPictureFadesInAndAnotherReplacesIt() {
            Theme.reducedMotion = true
            backdrop.kind = "phone"
            backdrop.source = picture
            tryVerify(() => shownPlate() !== null && shownPlate().opacity === 1)
            const first = shownPlate()
            verify(backdrop.showing)
            backdrop.source = other
            tryVerify(() => shownPlate() !== null && shownPlate() !== first)
            tryVerify(() => shownPlate().opacity === 1 && first.opacity === 0)
            backdrop.kind = "studio"
            tryVerify(() => plates().every(plate => plate.opacity === 0))
        }

        function test_noPictureWhileMirroringDrawsOnlyTheBase() {
            backdrop.kind = "solid"
            verify(!backdrop.pictured)
            verify(!findChild(backdrop, "studioLight").visible)
            backdrop.kind = "studio"
            verify(findChild(backdrop, "studioLight").visible)
        }

        function test_reducedTransparencyDrawsOnlyTheBase() {
            Theme.reducedMotion = true
            backdrop.kind = "phone"
            backdrop.source = picture
            tryVerify(() => backdrop.showing)
            Theme.reducedTransparency = true
            verify(!backdrop.pictured)
            tryVerify(() => plates().every(plate => !plate.visible))
            verify(!backdrop.showing)
        }

        function test_N5_aBrightPictureIsShadedUntilTheQuietTextReadsAt4_5() {
            backdrop.kind = "phone"
            backdrop.source = picture
            backdrop.brightest = 1
            verify(backdrop.boost > 0)
            const shade = Theme.glass.shadePicture
            const alpha = Theme.glass.shadePictureStops[1] + backdrop.boost
            const behind = Ambience.grey(shade) * alpha + Ambience.toEncoded(1) * (1 - alpha)
            for (const layers of [[Theme.glass.island], [Theme.glass.island, Theme.glass.card]]) {
                const surface = Ambience.toLinear(Ambience.surfaceOver(behind, layers))
                const reading = Ambience.contrast(Ambience.luminance(Theme.colors.textTertiary), surface)
                verify(reading >= 4.49, "contrast " + reading)
            }
        }

        function test_N5_aDarkPictureKeepsTheShadeOfTheTheme() {
            backdrop.kind = "phone"
            backdrop.source = picture
            backdrop.brightest = 0.02
            compare(backdrop.boost, 0)
            backdrop.brightest = -1
            compare(backdrop.boost, 0)
        }

        function test_N5_theLightThemeNeedsNoExtraShade() {
            Theme.dark = false
            backdrop.kind = "wallpaper"
            backdrop.source = picture
            backdrop.brightest = 1
            compare(backdrop.boost, 0)
        }

        function test_theWallpaperFollowsTheScreenAndOnlyMovesWithTheWindow() {
            backdrop.kind = "wallpaper"
            const window = backdrop.Window.window
            backdrop.screenRect = Qt.rect(window.x - 100, window.y - 50, 1920, 1080)
            compare(backdrop.place.x, -100)
            compare(backdrop.place.y, -50)
            compare(backdrop.place.width, 1920)
            backdrop.screenRect = Qt.rect(0, 0, 0, 0)
            verify(backdrop.place.x < 0 && backdrop.place.width > backdrop.width)
        }
    }
}
