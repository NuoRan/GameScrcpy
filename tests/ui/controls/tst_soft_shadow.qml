import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.Controls

Item {
    id: root

    width: 160
    height: 140

    Rectangle {
        anchors.fill: parent
        color: "white"
    }

    SoftShadow {
        id: cast

        x: 40
        y: 10
        width: 40
        height: 40
        color: "black"
        blur: 16
        spread: -14
        offset: 40
    }

    TestCase {
        name: "SoftShadow"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
        }

        function erf(x) {
            const t = 1 / (1 + 0.3275911 * Math.abs(x))
            const poly = t * (0.254829592 + t * (-0.284496736 + t * (1.421413741 + t * (-1.453152027 + t * 1.061405429))))
            return Math.sign(x) * (1 - poly * Math.exp(-x * x))
        }

        function blurredSpan(at, from, to, sigma) {
            const scale = 1 / (sigma * Math.SQRT2)
            return 0.5 * (erf((at - from) * scale) - erf((at - to) * scale))
        }

        function test_aSmallBoxCastsTheShadowAGaussianBlurOfItWould() {
            if (cast.GraphicsInfo.api === GraphicsInfo.Software)
                skip("the software scene graph runs no shaders; gs_soft_shadow checks this on the graphics card")
            waitForRendering(root)
            const image = grabImage(root)
            const scale = image.width / root.width
            const sigma = cast.blur / 2
            const left = -cast.spread
            const right = cast.width + cast.spread
            const top = cast.offset - cast.spread
            const bottom = cast.height + cast.offset + cast.spread
            for (const [lx, ly] of [[20, 60], [32, 60], [20, 48], [30, 70]]) {
                const coverage = blurredSpan(lx + 0.5, left, right, sigma) * blurredSpan(ly + 0.5, top, bottom, sigma)
                const drawn = image.pixel(Math.floor((cast.x + lx) * scale), Math.floor((cast.y + ly) * scale))
                const off = Math.abs(drawn.r - (1 - coverage))
                verify(off <= 4 / 255, `at ${lx},${ly} the shadow is off by ${off * 255}`)
            }
        }
    }
}
