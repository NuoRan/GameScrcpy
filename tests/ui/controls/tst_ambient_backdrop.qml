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
        seed: 1
    }

    TestCase {
        name: "AmbientBackdrop"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
        }

        function cleanup() {
            Theme.reducedTransparency = false
            Theme.reducedMotion = false
            Theme.dark = true
            Theme.style = "blue"
            backdrop.seed = 1
        }

        function sceneOf(style: string, dark: bool, seed: real): var {
            const theme = dark ? "dark" : "light"
            const palette = Theme.glass.backdropPalettes[style === "neutral" ? "neutral-" + theme : "blue"]
            const shade = style === "neutral" ? null : Theme.glass.backdropShades[theme]
            return Ambience.scene(theme, style, palette, shade, seed)
        }

        function test_aSeedAlwaysDrawsTheSamePictureAndAnotherSeedADifferentOne() {
            const first = sceneOf("blue", true, 1)
            const again = sceneOf("blue", true, 1)
            compare(JSON.stringify(again), JSON.stringify(first))
            const other = sceneOf("blue", true, 2)
            verify(JSON.stringify(other) !== JSON.stringify(first))
            compare(first.blobs.length, Theme.glass.backdropPalettes.blue.blobs.length)
        }

        function test_theBlueStyleIsShadedFromTopToBottomAndTheNeutralStyleIsNot() {
            verify(sceneOf("blue", true, 1).shade !== null)
            verify(sceneOf("blue", false, 1).shade !== null)
            compare(sceneOf("neutral", true, 1).shade, null)
            compare(sceneOf("neutral", false, 1).shade, null)
            compare(sceneOf("neutral", true, 1).blobs.length, Theme.glass.backdropPalettes["neutral-dark"].blobs.length)
        }

        function test_bothStylesOfAThemeShareTheInterfaceColors() {
            const island = Theme.glass.island
            const card = Theme.glass.card
            const text = Theme.colors.textPrimary
            Theme.style = "neutral"
            verify(Qt.colorEqual(Theme.glass.island, island))
            verify(Qt.colorEqual(Theme.glass.card, card))
            verify(Qt.colorEqual(Theme.colors.textPrimary, text))
            verify(backdrop.scene.shade === null)
        }

        function test_theLightsWanderTurnAndBreatheOverTime() {
            const scene = sceneOf("blue", true, 1)
            const start = Ambience.blobsAt(scene, 0)
            const later = Ambience.blobsAt(scene, 5)
            for (let index = 0; index < start.length; ++index) {
                verify(start[index].x !== later[index].x || start[index].y !== later[index].y)
                verify(start[index].cos !== later[index].cos)
                verify(start[index].rx !== later[index].rx)
                verify(start[index].a !== later[index].a)
            }
        }

        function test_reducedMotionHoldsTheFirstSecond() {
            Theme.reducedMotion = true
            verify(!backdrop.moving)
            compare(backdrop.at, BackdropClock.fixed ? BackdropClock.fixedTime : 0)
        }

        function test_reducedTransparencyDrawsOnlyTheBase() {
            Theme.reducedTransparency = true
            verify(findChild(backdrop, "solidBackdrop").visible)
            verify(!findChild(backdrop, "drawnBackdrop").visible)
            verify(Qt.colorEqual(findChild(backdrop, "solidBackdrop").color, Theme.glass.base))
            verify(!backdrop.moving)
        }

        function test_theShaderPaintsWhatTheAlgorithmWorksOut() {
            if (backdrop.GraphicsInfo.api === GraphicsInfo.Software)
                skip("the software scene graph runs no shaders; gs_backdrop_shader checks this on the graphics card")
            Theme.reducedMotion = true
            for (const style of ["blue", "neutral"]) {
                for (const dark of [true, false]) {
                    Theme.style = style
                    Theme.dark = dark
                    waitForRendering(backdrop)
                    const image = grabImage(backdrop)
                    for (const [x, y] of [[0.1, 0.1], [0.5, 0.5], [0.8, 0.3], [0.3, 0.9]]) {
                        const px = Math.floor(x * image.width)
                        const py = Math.floor(y * image.height)
                        const expected = backdrop.colorAt((px + 0.5) / image.width, (py + 0.5) / image.height)
                        const drawn = image.pixel(px, py)
                        const off = Math.max(Math.abs(drawn.r - expected[0]), Math.abs(drawn.g - expected[1]),
                                             Math.abs(drawn.b - expected[2]))
                        verify(off <= 3 / 255, `${style} ${dark ? "dark" : "light"} at ${x},${y} is off by ${off * 255}`)
                    }
                }
            }
        }
    }
}
