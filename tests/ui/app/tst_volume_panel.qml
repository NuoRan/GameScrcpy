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

    ToolbarButton {
        id: anchorButton

        x: 40
        y: 40
        iconName: "vol"
        text: "Volume"
    }

    Item {
        id: elsewhere

        width: 10
        height: 10
    }

    TestCase {
        name: "VolumePanel"
        when: windowShown

        property var panel: null

        function init() {
            failOnWarning(/.?/)
            elsewhere.forceActiveFocus()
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
            verify(panel.keyboardOpened)
            verify(!findChild(panel, "volumeStay").running)
            verify(panel.visible)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !panel.visible)
        }

        function test_R12_aPanelOpenedByThePointerStillClosesByItself() {
            mouseClick(anchorButton)
            verify(!anchorButton.activeFocus)
            panel.open()
            tryVerify(() => panel.opened)
            verify(!panel.keyboardOpened)
            verify(findChild(panel, "volumeStay").running)
            tryVerify(() => !panel.visible, Theme.motion.volumeStay * 2)
        }

        function test_R12_reopeningFromTheKeyboardAfterEscapeStillTakesFocus() {
            anchorButton.forceActiveFocus(Qt.TabFocusReason)
            panel.open()
            tryVerify(() => panel.opened)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !panel.visible)
            tryVerify(() => anchorButton.activeFocus)
            panel.open()
            tryVerify(() => panel.opened)
            const track = findChild(panel.contentItem, "volumeTrack")
            tryVerify(() => track.activeFocus)
            verify(panel.keyboardOpened)
            verify(!findChild(panel, "volumeStay").running)
            verify(panel.visible)
        }
    }
}
