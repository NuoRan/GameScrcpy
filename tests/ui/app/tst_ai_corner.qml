import QtQuick
import QtTest
import GameScrcpy.App
import GameScrcpy.Theme
import "../../../src/app/qml" as Source

Item {
    id: root

    width: 1000
    height: 700

    MouseArea {
        id: below

        property int presses: 0

        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onPressed: below.presses += 1

        TextInput {
            id: field

            width: 200
            height: 30
        }
    }

    Component {
        id: cornerMaker

        Source.AiCorner {}
    }

    TestCase {
        id: test

        name: "AiCorner"
        when: windowShown

        property var corner: null

        function init() {
            failOnWarning(/.?/)
            AppSettings.toursQuiet = true
            AppSettings.seenTours = []
            AppSettings.values = ({})
            AiChats.windowOpen = false
            below.presses = 0
        }

        function cleanup() {
            if (test.corner !== null)
                test.corner.destroy()
            test.corner = null
            AppSettings.toursQuiet = false
            AppSettings.seenTours = []
        }

        function makeCorner(): var {
            test.corner = cornerMaker.createObject(root)
            verify(test.corner !== null)
            waitForRendering(root)
            return test.corner
        }

        function opened(): var {
            const corner = test.makeCorner()
            const card = findChild(corner, "aiCard")
            verify(card !== null)
            corner.open = true
            tryVerify(() => card.visible && card.opacity === 1)
            return card
        }

        function onCard(card, fraction: real, header: bool): point {
            return test.corner.mapToItem(root, card.x + card.width * fraction,
                                         card.y + (header ? Theme.size.aiHeader / 2 : card.height / 2))
        }

        function test_R12_escapeCollapsesTheCard() {
            const card = test.opened()
            keyClick(Qt.Key_Escape)
            tryCompare(test.corner, "open", false)
            tryCompare(card, "visible", false)
            tryVerify(() => findChild(test.corner, "aiBubble").opacity === 1)
        }

        function test_R12_pressingBesideTheCardCollapsesItWithoutReachingThePageBelow() {
            const card = test.opened()
            mouseClick(root, Theme.space.lg, Theme.space.lg)
            tryCompare(test.corner, "open", false)
            tryCompare(card, "visible", false)
            compare(below.presses, 0)
        }

        function test_R12_pressingOnTheCardStaysOnTheCard() {
            const card = test.opened()
            const spot = test.onCard(card, 0.3, true)
            mouseClick(root, spot.x, spot.y)
            const middle = test.onCard(card, 0.5, false)
            mouseClick(root, middle.x, middle.y, Qt.RightButton)
            compare(below.presses, 0)
            verify(test.corner.open)
            verify(card.visible)
        }

        function test_R12_draggingTheHeaderMovesTheCardAndLeavesThePageAlone() {
            const card = test.opened()
            const before = Qt.point(card.x, card.y)
            const spot = test.onCard(card, 0.3, true)
            const step = Theme.space.xl
            mousePress(root, spot.x, spot.y)
            for (let moved = 1; moved <= 4; ++moved)
                mouseMove(root, spot.x - moved * step, spot.y - moved * step)
            mouseRelease(root, spot.x - 4 * step, spot.y - 4 * step)
            tryCompare(card, "x", before.x - 4 * step)
            compare(card.y, before.y - 4 * step)
            compare(below.presses, 0)
            verify(test.corner.open)
        }

        function test_R12_openingTheCardTakesTheKeyboardAwayFromThePage() {
            const corner = test.makeCorner()
            const card = findChild(corner, "aiCard")
            field.forceActiveFocus()
            verify(field.activeFocus)
            corner.open = true
            tryVerify(() => card.activeFocus)
            verify(!field.activeFocus)
            keyClick(Qt.Key_A)
            compare(field.text, "")
        }

        function test_R12_closingTheCardFromOutsideItsHostIsSeenByTheHost() {
            const card = test.opened()
            card.close()
            tryCompare(test.corner, "open", false)
            test.corner.toggle()
            tryVerify(() => card.visible && card.opacity === 1)
            verify(test.corner.open)
        }

        function test_R12_theCardsOwnTourKeepsTheCardOpenWhileItExplainsIt() {
            AppSettings.toursQuiet = false
            const card = test.opened()
            const tour = findChild(test.corner, "assistantTour")
            verify(tour !== null)
            tryVerify(() => tour.running && tour.visible)
            const spot = findChild(test.corner, "tourSpot")
            const face = findChild(test.corner, "aiCardFace")
            tryVerify(() => {
                const shown = spot.mapToItem(root, 0, 0)
                const held = face.mapToItem(root, 0, 0)
                return Math.abs(shown.x - held.x) < 1 && Math.abs(shown.y - held.y) < 1
            })
            mouseClick(root, Theme.space.lg, Theme.space.lg)
            verify(test.corner.open)
            verify(card.visible)
            compare(below.presses, 0)
            keyClick(Qt.Key_Escape)
            tryCompare(tour, "running", false)
            verify(test.corner.open)
            keyClick(Qt.Key_Escape)
            tryCompare(test.corner, "open", false)
        }

        function test_R12_aClosedCardThatHasNoRoomYetIsNotBlownUp() {
            const corner = cornerMaker.createObject(root)
            verify(corner !== null)
            test.corner = corner
            corner.anchors.fill = undefined
            corner.width = 0
            corner.height = 0
            const card = findChild(corner, "aiCard")
            verify(card !== null)
            verify(!card.wanted)
            verify(!card.visible)
            verify(card.closedScale <= 1)
            corner.width = root.width
            corner.height = root.height
            verify(card.width > Theme.size.aiBubble)
            compare(card.closedScale, Math.max(Theme.motion.bubbleScale, Theme.size.aiBubble / card.width))
        }

        function test_R12_aMovedBubbleComesBackWhenTheWindowGrowsAgain() {
            const corner = cornerMaker.createObject(root)
            verify(corner !== null)
            test.corner = corner
            corner.anchors.fill = undefined
            corner.width = root.width
            corner.height = root.height
            const bubble = findChild(corner, "aiBubble")
            corner.moveBubble(300, 200)
            const placed = Qt.point(bubble.x, bubble.y)
            compare(corner.width - bubble.x - bubble.width, 300)
            corner.width = 200
            corner.height = 150
            verify(bubble.x >= 0 && bubble.x + bubble.width <= corner.width)
            verify(bubble.y >= 0 && bubble.y + bubble.height <= corner.height)
            corner.width = root.width
            corner.height = root.height
            compare(bubble.x, placed.x)
            compare(bubble.y, placed.y)
        }
    }
}
