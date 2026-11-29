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
            fakeEditor.keyLogicFileRows = []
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
            nameField.selectAll()
            for (const character of "Hop")
                test.keyClick(character)
            compare(nameField.text, "Hop")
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
            codeField.selectAll()
            for (const character of "controls.hop")
                test.keyClick(character)
            compare(codeField.text, "controls.hop")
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

        function test_R12_theLogicRowNamesTheKeysOwnFileAndMarksTheDefault() {
            fakeEditor.keyLogicFileRows = [
                { file: "按键/F Fire.gsbp", control: "k1", default: true, unreadable: false, onDisk: true },
                { file: "按键/Space Jump.gsbp", control: "k2", default: false, unreadable: false, onDisk: false }
            ]
            makePanel(buttonRow)
            const row = findChild(test.panel, "keyLogicFile")
            verify(row !== null)
            verify(row.visible)
            const name = findChild(test.panel, "keyLogicName")
            verify(name !== null)
            compare(name.text, "F Fire.gsbp")
            const badge = findChild(test.panel, "keyLogicDefault")
            verify(badge !== null)
            verify(badge.visible)
            const open = findChild(test.panel, "openKeyLogic")
            verify(open !== null)
            let opened = []
            test.panel.logicRequested.connect(id => opened.push(id))
            open.clicked()
            compare(opened, ["k1"])
        }

        function test_R12_theLogicRowStaysAwayForAKeyWithoutALogicFile() {
            makePanel(buttonRow)
            const row = findChild(test.panel, "keyLogicFile")
            verify(row !== null)
            verify(!row.visible)
            const name = findChild(test.panel, "keyLogicName")
            verify(name !== null)
            compare(name.text, "")
        }

        function test_R12_theLogicRowMarksAFileThatCannotBeReadAndOneNotOnDisk() {
            fakeEditor.keyLogicFileRows = [
                { file: "按键/F Fire.gsbp", control: "k1", default: true, unreadable: true, onDisk: true }
            ]
            makePanel(buttonRow)
            const broken = findChild(test.panel, "keyLogicUnreadable")
            verify(broken !== null)
            verify(broken.visible)
            compare(broken.text, "Can't be read")
            const missing = findChild(test.panel, "keyLogicMissing")
            verify(missing !== null)
            verify(!missing.visible)

            fakeEditor.keyLogicFileRows = [
                { file: "按键/F Fire.gsbp", control: "k1", default: true, unreadable: false, onDisk: false }
            ]
            fakeEditor.contentRevision += 1
            tryVerify(() => findChild(test.panel, "keyLogicMissing").visible)
            compare(findChild(test.panel, "keyLogicMissing").text, "Not on disk")
            tryVerify(() => !findChild(test.panel, "keyLogicUnreadable").visible)
        }

        function test_R12_theLogicRowFollowsTheContentsRevision() {
            fakeEditor.keyLogicFileRows = [
                { file: "按键/F Fire.gsbp", control: "k1", default: true, unreadable: false, onDisk: true }
            ]
            makePanel(buttonRow)
            const name = findChild(test.panel, "keyLogicName")
            verify(name !== null)
            compare(name.text, "F Fire.gsbp")
            verify(findChild(test.panel, "keyLogicDefault").visible)
            fakeEditor.keyLogicFileRows = [
                { file: "按键/F Fire.gsbp", control: "k1", default: false, unreadable: false, onDisk: true }
            ]
            fakeEditor.contentRevision += 1
            tryVerify(() => !findChild(test.panel, "keyLogicDefault").visible)
        }
    }
}
