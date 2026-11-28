import QtQuick
import QtTest
import GameScrcpy.App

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
    }
}
