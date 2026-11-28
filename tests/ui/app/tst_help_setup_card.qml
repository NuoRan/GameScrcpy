import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.App

Item {
    id: root

    width: 900
    height: 700

    Item {
        id: host

        width: 760
        height: 600
    }

    TestCase {
        name: "HelpSetupCard"
        when: windowShown

        property var card: null

        function steps(): var {
            const found = []
            const walk = item => {
                for (const child of item.children) {
                    if (child.objectName === "helpStep")
                        found.push(child)
                    walk(child)
                }
            }
            walk(card)
            return found.sort((a, b) => a.index - b.index)
        }

        function init() {
            failOnWarning(/.?/)
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/HelpSetupCard.qml"))
            compare(component.status, Component.Ready, component.errorString())
            card = component.createObject(host, { width: host.width, vendorId: "plain" })
            verify(card !== null)
            waitForItemPolished(card)
        }

        function cleanup() {
            mouseMove(root, root.width - 1, root.height - 1)
            card.destroy()
            card = null
        }

        function test_R12_pointingAtAStepDoesNotChangeWhichOneIsShown() {
            const list = steps()
            compare(list.length, 3)
            compare(card.shown, 1)
            mouseMove(list[0], list[0].width / 2, list[0].height / 2)
            compare(card.shown, 1)
            mouseClick(list[0], list[0].width / 2, list[0].height / 2)
            compare(card.shown, 0)
            mouseMove(list[2], list[2].width / 2, list[2].height / 2)
            compare(card.shown, 0)
        }

        function test_R12_stepsAreChosenFromTheKeyboard() {
            const list = steps()
            list[0].forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Space)
            compare(card.shown, 0)
            keyClick(Qt.Key_Down)
            compare(card.shown, 1)
            verify(steps()[1].activeFocus)
            keyClick(Qt.Key_Return)
            compare(card.shown, 1)
        }

        function test_R12_switchingToAPhoneWithMoreStepsRebuildsTheDotsQuietly() {
            compare(steps().length, 3)
            card.vendorId = "switch"
            tryCompare(card.steps, "length", 4)
            card.vendorId = "plain"
            tryCompare(card.steps, "length", 3)
        }
    }
}
