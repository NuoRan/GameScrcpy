import QtQuick
import QtTest

Item {
    id: root

    width: 900
    height: 400

    Loader {
        id: loader

        width: root.width
        height: root.height
        source: "../../../src/app/qml/LatencyTestCard.qml"
    }

    TestCase {
        name: "LatencyTestCard"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
        }

        function test_r10MoreThanHalfOverTheRangeGivesNoMedian() {
            const card = loader.item
            verify(card !== null)
            card.progress = ({ running: false, measured: 2, target: 5, missed: 0, slow: 3, slowAfterMs: 2000,
                               samples: 2, medianMs: 0, lowMs: 0, highMs: 0, overRange: true })
            compare(card.headline, "Real latency over 2 s")
            verify(card.detail.indexOf("3 of 5 presses were slower than 2 s") >= 0)
        }

        function test_r10AMedianStillNamesTheSlowPresses() {
            const card = loader.item
            card.progress = ({ running: false, measured: 3, target: 4, missed: 0, slow: 1, slowAfterMs: 2000,
                               samples: 3, medianMs: 48.2, lowMs: 41, highMs: 57.4 })
            compare(card.headline, "Real latency 48 ms")
            verify(card.detail.indexOf("median of 3 presses, 41 to 57 ms") >= 0)
            verify(card.detail.indexOf("1 slower than 2 s") >= 0)
        }

        function test_r10TooFewPressesStillNamesTheSlowOnes() {
            const card = loader.item
            card.progress = ({ running: false, measured: 1, target: 10, missed: 0, slow: 2, slowAfterMs: 2000 })
            compare(card.headline, "Too few presses to measure")
            verify(card.detail.indexOf("2 of 3 presses were slower than 2 s") >= 0)
        }
    }
}
