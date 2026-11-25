import QtQuick
import QtTest
import "../../../src/app/qml/BentoLayout.js" as BentoLayout

TestCase {
    name: "BentoLayout"

    function init() {
        failOnWarning(/.?/)
    }

    function test_R12_aMirroringPhoneTakesTwoColumnsAndTwoRowsAndTheOthersFillAroundIt() {
        const plan = BentoLayout.arrange(5, 3, 300, 12, true, [400, 180, 180, 180, 180], 176)
        compare(plan.places.length, 5)
        compare(plan.places[0].x, 0)
        compare(plan.places[0].width, 612)
        compare(plan.places[1].x, 624)
        compare(plan.places[1].y, 0)
        compare(plan.places[2].x, 624)
        compare(plan.places[2].y, plan.places[1].height + 12)
        compare(plan.places[0].height, plan.places[1].height + 12 + plan.places[2].height)
        verify(plan.places[0].height >= 400)
        compare(plan.places[3].x, 0)
        compare(plan.places[4].x, 312)
        compare(plan.places[3].y, plan.places[4].y)
        compare(plan.height, plan.places[3].y + plan.places[3].height)
    }

    function test_R12_aLonePhoneSpansTheWholeRow() {
        const plan = BentoLayout.arrange(1, 4, 250, 12, true, [300], 176)
        compare(plan.places[0].width, 4 * 250 + 3 * 12)
        compare(plan.places[0].height, 300)
        compare(plan.height, 300)
    }

    function test_R12_tilesInARowShareTheTallestHeightAndNeverGoBelowTheMinimum() {
        const plan = BentoLayout.arrange(4, 3, 300, 12, false, [150, 220, 190, 100], 176)
        compare(plan.places[0].height, 220)
        compare(plan.places[1].height, 220)
        compare(plan.places[2].height, 220)
        compare(plan.places[3].height, 176)
        compare(plan.places[3].y, 232)
    }

    function test_R12_twoColumnsPutTheMirroringPhoneOnItsOwnRow() {
        const plan = BentoLayout.arrange(3, 2, 400, 12, true, [260, 180, 180], 176)
        compare(plan.places[0].width, 812)
        compare(plan.places[1].y, 272)
        compare(plan.places[2].y, 272)
        compare(plan.places[2].x, 412)
    }

    function test_R12_noDevicesMakeNoHeight() {
        const plan = BentoLayout.arrange(0, 3, 300, 12, true, [], 176)
        compare(plan.places.length, 0)
        compare(plan.height, 0)
    }
}
