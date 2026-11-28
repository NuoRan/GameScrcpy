import QtQuick
import QtTest
import GameScrcpy.App
import GameScrcpy.Theme

Item {
    id: root

    width: 1000
    height: 800

    Item {
        id: host

        anchors.fill: parent
    }

    TestCase {
        id: test

        name: "SyncDialog"
        when: windowShown

        property var dialog: null

        function reset() {
            DeviceManager.mirrors = [{ serial: "SER", name: "Lead" }]
            DeviceManager.syncCandidateList = [
                { serial: "SER2", name: "Demo 2", state: "online", note: "", checked: true, enabled: true },
                { serial: "SER3", name: "Demo 3", state: "unauthorized", note: "", checked: false, enabled: false }
            ]
            DeviceManager.syncOptionMap = { syncing: false, touches: true, keys: true }
        }

        function makeDialog(): var {
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/SyncDialog.qml"))
            compare(component.status, Component.Ready, component.errorString())
            const item = component.createObject(host, { serial: "SER" })
            verify(item !== null)
            return item
        }

        function init() {
            failOnWarning(/.?/)
            test.reset()
            test.dialog = test.makeDialog()
            test.dialog.show()
            tryVerify(() => test.dialog.opened)
        }

        function cleanup() {
            test.dialog.destroy()
            test.dialog = null
        }

        function test_R12_theDecorationCheckboxIsNotExposedToScreenReaders() {
            const rows = findChild(test.dialog, "syncCandidates")
            verify(rows !== null)
            const entry = findChild(rows, "syncCandidate")
            verify(entry !== null)
            compare(entry.Accessible.role, Accessible.CheckBox)
            compare(entry.Accessible.name, "Demo 2")

            const mark = findChild(entry, "syncCandidateMark")
            verify(mark !== null)
            compare(mark.Accessible.ignored, true)
        }

        function test_R12_aCandidateShowsTheStateItIsInAndWhyItCannotFollow() {
            DeviceManager.syncCandidateList = [
                { serial: "SER2", name: "Demo 2", state: "mirroring", note: "", checked: true, enabled: true },
                { serial: "SER3", name: "Demo 3", state: "online", note: "Leads its own sync", checked: false,
                  enabled: false },
                { serial: "SER4", name: "Demo 4", state: "unauthorized", note: "", checked: false, enabled: false }
            ]
            test.dialog.show()
            const rows = findChild(test.dialog, "syncCandidates")
            verify(rows !== null)
            tryCompare(rows, "count", 3)
            tryVerify(() => rows.itemAtIndex(2) !== null)
            const shown = []
            for (let index = 0; index < 3; ++index) {
                const row = rows.itemAtIndex(index)
                verify(row !== null)
                const state = findChild(row, "syncCandidateState")
                verify(state !== null)
                shown.push(state.text)
            }
            compare(shown, ["Mirroring", "Online · Leads its own sync", "Waiting for authorization"])
            verify(Qt.colorEqual(findChild(rows.itemAtIndex(2), "syncCandidateState").color, Theme.colors.warningText))
        }
    }
}
