import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Item {
    id: root

    width: 480
    height: 520

    CommandState {
        id: mute

        command: "mirror.mute"
        title: "Mute"
    }

    Button {
        id: anchorButton

        x: 40
        y: 40
        text: "Volume"
    }

    TestCase {
        name: "VolumePanel"
        when: windowShown

        property var panel: null

        function init() {
            failOnWarning(/.?/)
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/VolumePanel.qml"))
            compare(component.status, Component.Ready, component.errorString())
            panel = component.createObject(anchorButton, { muteCommand: mute, y: anchorButton.height })
            verify(panel !== null)
        }

        function cleanup() {
            panel.close()
            tryVerify(() => !panel.visible)
            panel.destroy()
            panel = null
        }

        function test_R12_aPanelOpenedFromTheKeyboardTakesFocusAndStays() {
            anchorButton.forceActiveFocus(Qt.TabFocusReason)
            panel.open()
            tryVerify(() => panel.opened)
            const track = findChild(panel.contentItem, "volumeTrack")
            tryVerify(() => track.activeFocus)
            wait(Theme.motion.volumeStay + Theme.motion.fadeIn)
            verify(panel.visible)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !panel.visible)
        }

        function test_R12_aPanelOpenedByThePointerStillClosesByItself() {
            anchorButton.forceActiveFocus(Qt.MouseFocusReason)
            panel.open()
            tryVerify(() => panel.opened)
            tryVerify(() => !panel.visible, Theme.motion.volumeStay * 2)
        }
    }
}
