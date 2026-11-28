import QtQuick
import QtTest
import GameScrcpy.Controls

Item {
    id: root

    width: 640
    height: 480

    Item {
        id: outside

        anchors.fill: parent
    }

    FloatingToolbar {
        id: toolbar

        x: 20
        y: 20

        ToolbarButton {
            id: skipped

            objectName: "skipped"
            iconName: "arrow-left"
            enabled: false
        }
        ToolbarButton {
            id: hidden

            objectName: "hidden"
            iconName: "house"
            visible: false
        }
        ToolbarButton {
            id: first

            objectName: "first"
            iconName: "arrow-left"
        }
        ToolbarButton {
            id: second

            objectName: "second"
            iconName: "house"
        }
        ToolbarButton {
            id: third

            objectName: "third"
            iconName: "cd"
        }
    }

    TestCase {
        name: "FloatingToolbarFocus"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            outside.forceActiveFocus(Qt.OtherFocusReason)
            toolbar.hideDelay = 200
            toolbar.conceal()
            tryVerify(() => !toolbar.shown && !toolbar.holdsFocus)
        }

        function showToolbar() {
            toolbar.reveal()
            verify(toolbar.shown)
            verify(toolbar.visible)
        }

        function test_R12_focusFirstTakesTheFirstAvailableButton() {
            showToolbar()
            compare(toolbar.focusFirst(Qt.TabFocusReason), true)
            tryVerify(() => first.activeFocus)
            verify(first.visualFocus)
            verify(toolbar.holdsFocus)
            verify(!skipped.activeFocus)
            verify(!hidden.activeFocus)
        }

        function test_R12_tabAndShiftTabCycleInsideTheToolbar() {
            showToolbar()
            compare(toolbar.focusFirst(Qt.TabFocusReason), true)
            tryVerify(() => first.activeFocus)

            keyClick(Qt.Key_Tab)
            tryVerify(() => second.activeFocus)
            verify(toolbar.holdsFocus)
            verify(!outside.activeFocus)
            keyClick(Qt.Key_Tab)
            tryVerify(() => third.activeFocus)
            keyClick(Qt.Key_Tab)
            tryVerify(() => first.activeFocus)
            verify(!outside.activeFocus)

            keyClick(Qt.Key_Backtab, Qt.ShiftModifier)
            tryVerify(() => third.activeFocus)
            keyClick(Qt.Key_Backtab, Qt.ShiftModifier)
            tryVerify(() => second.activeFocus)
            verify(toolbar.holdsFocus)
            verify(!outside.activeFocus)
        }

        function test_R12_holdsFocusFollowsTheActiveFocus() {
            showToolbar()
            compare(toolbar.focusFirst(Qt.TabFocusReason), true)
            verify(toolbar.holdsFocus)
            outside.forceActiveFocus(Qt.OtherFocusReason)
            tryVerify(() => !toolbar.holdsFocus)
        }

        function test_R12_holdingFocusKeepsTheIdleTimerStopped() {
            toolbar.hideDelay = 60
            showToolbar()
            compare(toolbar.focusFirst(Qt.TabFocusReason), true)
            const idle = findChild(toolbar, "idle")
            verify(idle !== null)
            verify(!idle.running)
            for (let step = 0; step < 6; ++step) {
                wait(25)
                verify(toolbar.shown)
                verify(!idle.running)
            }
            outside.forceActiveFocus(Qt.OtherFocusReason)
            tryVerify(() => !toolbar.holdsFocus)
            tryVerify(() => !toolbar.shown, 1000)
        }

        function test_R12_focusFirstReportsWhenNothingIsAvailable() {
            const empty = createTemporaryQmlObject(
                "import QtQuick\nimport GameScrcpy.Controls\n"
                + "FloatingToolbar {\nvisible: true\nToolbarButton { visible: false }\n}", root)
            compare(empty.focusFirst(Qt.TabFocusReason), false)
            verify(!empty.holdsFocus)
        }
    }
}
