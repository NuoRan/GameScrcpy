import QtQuick
import QtQuick.Templates as T
import QtTest
import GameScrcpy.Theme
import GameScrcpy.Controls

Item {
    id: root

    property var panel: null

    width: 600
    height: 700

    Component.onCompleted: {
        const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/StartPanel.qml"))
        root.panel = component.createObject(root, { width: Theme.size.startPanel })
    }

    T.TextField {
        id: pictureStandin

        objectName: "pictureStandin"
        x: 10
        y: 10
        width: 120
    }

    T.TextField {
        id: outsideStandin

        objectName: "outsideStandin"
        x: 10
        y: 40
        width: 120
    }

    MouseArea {
        id: pressRecorder

        objectName: "pressRecorder"
        anchors.fill: parent
        property int presses: 0
        onPressed: (mouse) => {
            ++pressRecorder.presses
        }
    }

    TestCase {
        name: "StartPanel"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            verify(root.panel !== null)
            if (root.panel.visible)
                root.panel.close()
        }

        function test_theStartPanelIsTallEnoughForItsHeadingAndItsChoices() {
            const panel = root.panel
            panel.open()
            tryVerify(() => panel.visible)
            waitForRendering(root)
            let bottom = 0
            for (const child of panel.contentItem.children) {
                if (child.visible && child.anchors.fill !== panel.contentItem)
                    bottom = Math.max(bottom, child.y + child.height)
            }
            verify(bottom > 0)
            fuzzyCompare(panel.implicitHeight, bottom + Theme.space.lg, 0.5)
            panel.close()
        }

        function test_R12_tabStaysInsideThePanel() {
            const panel = root.panel
            panel.open()
            tryVerify(() => panel.visible)
            panel.contentItem.forceActiveFocus()
            for (let step = 0; step < 8; ++step)
                keyClick(Qt.Key_Tab)
            let inside = false
            let walk = root.Window.window.activeFocusItem
            while (walk !== null) {
                if (walk === panel.contentItem) {
                    inside = true
                    break
                }
                walk = walk.parent
            }
            verify(inside)
            panel.close()
        }

        function test_R12_clickingOutsideClosesThePanel() {
            const panel = root.panel
            panel.open()
            tryVerify(() => panel.visible)
            mousePress(root, root.width - 5, root.height - 5)
            tryVerify(() => !panel.visible)
            mouseRelease(root, root.width - 5, root.height - 5)
        }

        function test_R12_closingGivesFocusBackToWhatHeldIt() {
            const panel = root.panel
            pictureStandin.forceActiveFocus()
            tryVerify(() => pictureStandin.activeFocus)

            panel.open()
            tryVerify(() => panel.visible)
            verify(!pictureStandin.activeFocus)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !panel.visible)
            tryVerify(() => pictureStandin.activeFocus)

            panel.open()
            tryVerify(() => panel.visible)
            verify(!pictureStandin.activeFocus)
            mousePress(root, root.width - 5, root.height - 5)
            tryVerify(() => !panel.visible)
            mouseRelease(root, root.width - 5, root.height - 5)
            tryVerify(() => pictureStandin.activeFocus)

            panel.open()
            tryVerify(() => panel.visible)
            verify(!pictureStandin.activeFocus)
            panel.close()
            tryVerify(() => !panel.visible)
            tryVerify(() => pictureStandin.activeFocus)

            panel.open()
            tryVerify(() => panel.visible)
            outsideStandin.forceActiveFocus()
            panel.close()
            tryVerify(() => !panel.visible)
            tryVerify(() => outsideStandin.activeFocus)
        }

        function test_R12_thePanelFollowsTheAgreedClosePolicy() {
            const panel = root.panel
            compare(panel.closePolicy, T.Popup.CloseOnEscape)
            verify(panel.follower !== null)
            verify(panel.follower.dismissible)
            compare(panel.follower.pressOutside, PopupFollower.Closes)
        }

        function test_R12_clickingOutsideToCloseDoesNotReachThePicture() {
            const panel = root.panel
            pressRecorder.presses = 0
            panel.open()
            tryVerify(() => panel.visible)
            mousePress(root, root.width - 5, root.height - 5)
            tryVerify(() => !panel.visible)
            mouseRelease(root, root.width - 5, root.height - 5)
            compare(pressRecorder.presses, 0)
        }
    }
}
