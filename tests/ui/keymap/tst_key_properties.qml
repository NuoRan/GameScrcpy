import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 360
    height: 720

    ProfileEditor {
        id: fakeEditor
    }

    TestCase {
        id: test

        name: "KeyProperties"
        when: windowShown

        property var panel: null
        property var panelComponent: null
        property int finishedCount: 0

        readonly property var buttonRow: ({
            id: "k1", name: "Jump", type: "button", enabled: true, keys: "",
            logicKey: false, component: ""
        })

        function initTestCase() {
            failOnWarning(/.?/)
            test.panelComponent = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/KeyProperties.qml"))
            compare(test.panelComponent.status, Component.Ready, test.panelComponent.errorString())
        }

        function init() {
            failOnWarning(/.?/)
            fakeEditor.selection = ["k1"]
            fakeEditor.selectCalls = []
            fakeEditor.cells = []
            test.finishedCount = 0
        }

        function cleanup() {
            if (test.panel !== null)
                test.panel.destroy()
            test.panel = null
        }

        function makePanel(row) {
            test.panel = test.panelComponent.createObject(root, {
                width: root.width,
                height: root.height,
                editor: fakeEditor,
                row: row,
                iconName: "grid",
                typeText: "Button",
                typeHint: ""
            })
            verify(test.panel !== null)
            test.panel.finished.connect(() => ++test.finishedCount)
        }

        function test_R12_escapeInTheIslandCancelsTheSelection() {
            makePanel(buttonRow)
            const startSwitch = findChild(test.panel, "onAtStartSwitch")
            verify(startSwitch !== null)
            startSwitch.forceActiveFocus()
            verify(startSwitch.activeFocus)
            test.keyClick(Qt.Key_Escape)
            compare(fakeEditor.selection, [])
            verify(test.finishedCount === 1)
        }

        function test_R12_escapeRevertsTheNameBeforeCancelling() {
            makePanel(buttonRow)
            const nameField = findChild(test.panel, "propertyName")
            verify(nameField !== null)
            nameField.forceActiveFocus()
            nameField.text = "Hop"
            test.keyClick(Qt.Key_Escape)
            compare(nameField.text, "Jump")
            compare(fakeEditor.selectCalls.length, 0)
            verify(nameField.activeFocus)
            test.keyClick(Qt.Key_Escape)
            compare(fakeEditor.selectCalls.length, 1)
            compare(fakeEditor.selectCalls[0], [])
            compare(fakeEditor.selection, [])
            verify(test.finishedCount === 1)
        }

        function test_R12_escapeRevertsTheCodeNameBeforeCancelling() {
            makePanel(buttonRow)
            const codeField = findChild(test.panel, "propertyCodeName")
            verify(codeField !== null)
            codeField.forceActiveFocus()
            codeField.text = "controls.hop"
            test.keyClick(Qt.Key_Escape)
            compare(codeField.text, "k1")
            compare(fakeEditor.selectCalls.length, 0)
            test.keyClick(Qt.Key_Escape)
            compare(fakeEditor.selectCalls.length, 1)
            compare(fakeEditor.selectCalls[0], [])
            compare(fakeEditor.selection, [])
        }

        function test_R12_escapeFromADropdownFirstClosesItThenCancels() {
            fakeEditor.cells = [
                { name: "Fire", action: "none", control: "" },
                { name: "Blast", action: "none", control: "" }
            ]
            makePanel({
                id: "k1", name: "Spin", type: "actionWheel", enabled: true, keys: "",
                logicKey: false, component: ""
            })
            const actionSelect = findChild(test.panel, "wheelCellAction")
            verify(actionSelect !== null)
            actionSelect.forceActiveFocus()
            test.keyClick(Qt.Key_Space)
            tryVerify(() => actionSelect.expanded)
            test.keyClick(Qt.Key_Escape)
            tryVerify(() => !actionSelect.expanded)
            compare(fakeEditor.selectCalls.length, 0)
            test.keyClick(Qt.Key_Escape)
            compare(fakeEditor.selectCalls.length, 1)
            compare(fakeEditor.selectCalls[0], [])
            compare(fakeEditor.selection, [])
        }
    }
}
