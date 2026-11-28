import QtQuick
import QtTest
import GameScrcpy.Controls
import GameScrcpy.App

Item {
    id: root

    width: 640
    height: 400

    TestCase {
        name: "ShortcutRow"
        when: windowShown

        property var row: null

        function makeRow() {
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/ShortcutRow.qml"))
            compare(component.status, Component.Ready, component.errorString())
            const made = component.createObject(root, {
                commandId: "device.fullscreen",
                title: "Full screen",
                keys: [],
                defaultText: "F11",
                defaultPortable: "F11",
                custom: false,
                conflicted: false,
                width: root.width
            })
            verify(made !== null)
            return made
        }

        function init() {
            failOnWarning(/.?/)
            Commands.calls = []
            Commands.conflictsOf = ({})
            if (row !== null)
                row.destroy()
            row = makeRow()
        }

        function cleanup() {
            if (row !== null) {
                row.destroy()
                row = null
            }
        }

        function test_R10_aRowReadsItsCommandAndItsKeys() {
            compare(row.Accessible.role, Accessible.Grouping)
            compare(row.Accessible.name, "Full screen · Not set")
            row.keys = ["Ctrl", "F11"]
            compare(row.Accessible.name, "Full screen · Ctrl F11")
        }

        function test_R10_theFieldBeingRecordedSaysWhatItWaitsFor() {
            row.keys = ["F11"]
            row.capturing = true
            const field = findChild(row, "captureField")
            verify(field !== null)
            verify(field.visible)
            compare(field.Accessible.role, Accessible.StaticText)
            compare(field.Accessible.name, "Recording a shortcut")
            compare(field.Accessible.description, "Press keys or a mouse button…")
        }

        function test_R12_escapeCancelsRecordingInsteadOfBeingRecorded() {
            row.keys = ["F11"]
            row.begin()
            verify(row.capturing)
            const capture = findChild(row, "shortcutCapture")
            verify(capture !== null)
            verify(!capture.recordsEscape)
            capture.cancelled()
            verify(!row.capturing)
            compare(Commands.calls.length, 0)
        }

        function test_R12_theRecordingCancelHintIsAKeyboardButton() {
            row.keys = ["F11"]
            row.begin()
            verify(row.capturing)
            const cancel = findChild(row, "cancelCapture")
            verify(cancel !== null)
            compare(cancel.Accessible.role, Accessible.Button)
            compare(cancel.Accessible.name, "Cancel")
            verify(cancel.activeFocusOnTab)
            const ring = findChild(cancel, "cancelCaptureFocus")
            verify(ring !== null)
            verify(!ring.visible)
            keyClick(Qt.Key_Tab)
            verify(cancel.activeFocus)
            verify(ring.visible)
            keyClick(Qt.Key_Return)
            verify(!row.capturing)
            compare(Commands.calls.length, 0)
        }

        function test_R10_aRowThatDoesNothingSaysWhy() {
            row.keys = ["Ctrl", "K"]
            compare(row.Accessible.description, "")
            row.conflicted = true
            compare(row.Accessible.description, "Not in effect: another command uses these keys.")
        }

        function test_R10_aClashIsPartOfTheRow() {
            row.keys = ["Ctrl", "K"]
            Commands.conflictsOf = ({ "device.fullscreen": ["Reload"] })
            row.pending = "Ctrl+K"
            compare(row.Accessible.description, "Also used by “Reload”. Using it here removes it there.")
        }
    }
}
