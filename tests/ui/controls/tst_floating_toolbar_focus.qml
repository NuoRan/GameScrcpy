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
        activeFocusOnTab: true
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

    Item {
        id: after

        x: 20
        y: 80
        width: 40
        height: 40
        activeFocusOnTab: true
    }

    Item {
        id: holder

        x: 300
        y: 20
        width: 180
        height: 80
        visible: false

        FloatingToolbar {
            id: nestedToolbar

            x: 8
            y: 8

            ToolbarButton {
                id: nestedButton

                objectName: "nested"
                iconName: "arrow-left"
            }
        }
    }

    SignalSpy {
        id: dropped

        target: toolbar
        signalName: "focusDropped"
    }

    SignalSpy {
        id: nestedDropped

        target: nestedToolbar
        signalName: "focusDropped"
    }

    TestCase {
        name: "FloatingToolbarFocus"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            dropped.clear()
            nestedDropped.clear()
            toolbar.pinned = false
            nestedToolbar.conceal()
            holder.visible = false
            mouseMove(root, root.width - 8, root.height - 8)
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
            verify(!after.activeFocus)
            keyClick(Qt.Key_Tab)
            tryVerify(() => third.activeFocus)
            verify(!after.activeFocus)
            keyClick(Qt.Key_Tab)
            tryVerify(() => first.activeFocus)
            verify(!outside.activeFocus)
            verify(!after.activeFocus)

            keyClick(Qt.Key_Backtab, Qt.ShiftModifier)
            tryVerify(() => third.activeFocus)
            verify(!outside.activeFocus)
            verify(!after.activeFocus)
            keyClick(Qt.Key_Backtab, Qt.ShiftModifier)
            tryVerify(() => second.activeFocus)
            verify(toolbar.holdsFocus)
            verify(!outside.activeFocus)
            verify(!after.activeFocus)
        }

        function test_R12_holdsFocusFollowsTheActiveFocus() {
            showToolbar()
            compare(toolbar.focusFirst(Qt.TabFocusReason), true)
            verify(toolbar.holdsFocus)
            outside.forceActiveFocus(Qt.OtherFocusReason)
            tryVerify(() => !toolbar.holdsFocus)
        }

        function test_R12_holdingFocusKeepsTheIdleTimerStopped() {
            showToolbar()
            compare(toolbar.focusFirst(Qt.TabFocusReason), true)
            tryVerify(() => first.activeFocus)
            verify(toolbar.holdsFocus)
            const idle = findChild(toolbar, "idle")
            verify(idle !== null)
            verify(!idle.running)

            toolbar.hideDelay = 60
            verify(!idle.running)
            verify(toolbar.shown)
            toolbar.hideDelay = 120
            verify(!idle.running)
            verify(toolbar.shown)

            toolbar.pinned = true
            verify(!idle.running)
            verify(toolbar.shown)
            toolbar.pinned = false
            verify(!idle.running)
            verify(toolbar.shown)

            mouseMove(toolbar, 2, toolbar.height / 2)
            tryVerify(() => toolbar.hovered)
            verify(!idle.running)
            verify(toolbar.shown)
            mouseMove(root, root.width - 8, root.height - 8)
            tryVerify(() => !toolbar.hovered)
            verify(!idle.running)
            verify(toolbar.shown)

            outside.forceActiveFocus(Qt.OtherFocusReason)
            tryVerify(() => !toolbar.holdsFocus)
            tryVerify(() => idle.running)
            tryVerify(() => !toolbar.shown, 1000)
        }

        function test_R12_hidingWhileFocusedDropsFocusAndTellsTheOverlay() {
            showToolbar()
            compare(toolbar.focusFirst(Qt.TabFocusReason), true)
            tryVerify(() => first.activeFocus)
            verify(toolbar.holdsFocus)

            dropped.clear()
            toolbar.conceal()
            tryVerify(() => !toolbar.visible)
            tryCompare(dropped, "count", 1)
            for (let index = 0; index < toolbar.pieces.length; ++index)
                verify(!toolbar.pieces[index].focus)
            verify(!first.activeFocus)
            verify(!toolbar.holdsFocus)

            toolbar.reveal()
            tryVerify(() => toolbar.visible)
            verify(!first.activeFocus)
            verify(!toolbar.holdsFocus)
            compare(dropped.count, 1)
        }

        function test_R12_hidingWithoutFocusStaysSilent() {
            showToolbar()
            verify(!toolbar.holdsFocus)

            dropped.clear()
            toolbar.conceal()
            tryVerify(() => !toolbar.visible)
            compare(dropped.count, 0)
        }

        function test_R12_hidingTheParentDropsFocusLikeConceal() {
            holder.visible = true
            nestedToolbar.reveal()
            verify(nestedToolbar.shown)
            verify(nestedToolbar.visible)
            compare(nestedToolbar.focusFirst(Qt.TabFocusReason), true)
            tryVerify(() => nestedButton.activeFocus)
            verify(nestedToolbar.holdsFocus)

            nestedDropped.clear()
            holder.visible = false
            tryVerify(() => !nestedToolbar.visible)
            tryCompare(nestedDropped, "count", 1)
            for (let index = 0; index < nestedToolbar.pieces.length; ++index)
                verify(!nestedToolbar.pieces[index].focus)
            verify(!nestedButton.activeFocus)
            verify(!nestedToolbar.holdsFocus)

            holder.visible = true
            tryVerify(() => nestedToolbar.visible)
            verify(!nestedButton.activeFocus)
            verify(!nestedToolbar.holdsFocus)
            compare(nestedDropped.count, 1)
        }

        function test_R12_aSingleButtonKeepsTheTabRing() {
            const solo = createTemporaryQmlObject(
                "import QtQuick\nimport GameScrcpy.Controls\n"
                + "FloatingToolbar {\nx: 300\ny: 300\n"
                + "ToolbarButton { objectName: \"solo\"; iconName: \"arrow-left\" }\n}", root)
            solo.reveal()
            verify(solo.shown)
            verify(solo.visible)
            const soloButton = findChild(solo, "solo")
            verify(soloButton !== null)
            compare(solo.focusFirst(Qt.TabFocusReason), true)
            tryVerify(() => soloButton.activeFocus)

            keyClick(Qt.Key_Tab)
            verify(soloButton.activeFocus)
            verify(!outside.activeFocus)
            verify(!after.activeFocus)

            keyClick(Qt.Key_Backtab, Qt.ShiftModifier)
            verify(soloButton.activeFocus)
            verify(!outside.activeFocus)
            verify(!after.activeFocus)

            outside.forceActiveFocus(Qt.OtherFocusReason)
            tryVerify(() => !soloButton.activeFocus)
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
