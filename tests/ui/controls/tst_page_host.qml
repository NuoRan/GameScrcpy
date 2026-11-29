import QtQuick
import QtTest
import GameScrcpy.Controls
import "../../../src/ui/controls" as Real

Item {
    id: root

    width: 400
    height: 240

    Real.PageHost {
        id: pages

        width: root.width
        height: root.height

        Item {
            id: oldPage

            Button {
                id: oldButton

                property int clicks: 0

                anchors.fill: parent
                text: "Old"
                onClicked: ++clicks
            }
        }

        Item {
            id: newPage

            Button {
                id: newButton

                property int clicks: 0

                anchors.fill: parent
                text: "New"
                onClicked: ++clicks
            }
        }
    }

    TestCase {
        name: "PageHost"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            oldButton.clicks = 0
            newButton.clicks = 0
            pages.show(oldPage)
            tryVerify(() => oldPage.visible && oldPage.opacity === 1)
            oldButton.forceActiveFocus()
        }

        function cleanup() {
            pages.show(oldPage)
            tryVerify(() => oldPage.visible && oldPage.opacity === 1)
        }

        function test_R12_anExitingPageTakesNoMouseOrKeysMidAnimation() {
            verify(oldButton.activeFocus)
            pages.show(newPage)
            mouseClick(oldButton)
            compare(oldButton.clicks, 0)
            keyClick(Qt.Key_Space)
            compare(oldButton.clicks, 0)
            tryVerify(() => newPage.visible)
            mouseClick(newButton)
            compare(newButton.clicks, 1)
            tryVerify(() => !oldPage.visible && newPage.opacity === 1)
            mouseClick(newButton)
            compare(newButton.clicks, 2)
            compare(oldButton.clicks, 0)
        }

        function test_R12_theShownPageStaysEnabledWhenHostedDirectly() {
            pages.show(newPage)
            tryVerify(() => newPage.visible && newPage.opacity === 1 && !oldPage.visible)
            verify(newPage.enabled)
            mouseClick(newButton)
            compare(newButton.clicks, 1)
        }
    }
}
