import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 900
    height: 700

    property var picker: null

    QtObject {
        id: recordings

        property string phone: "Pixel 8 Pro"
        property bool loading: false
        property int refreshed: 0
        property var entries: []

        function refresh() {
            refreshed += 1
        }
    }

    Component.onCompleted: {
        const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/RecordingPicker.qml"))
        picker = component.createObject(root, { recordings: recordings, logicName: "R fire" })
    }

    SignalSpy {
        id: chosenSpy

        target: root.picker
        signalName: "recordingChosen"
    }

    SignalSpy {
        id: recordSpy

        target: root.picker
        signalName: "recordWanted"
    }

    TestCase {
        name: "RecordingPicker"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            verify(root.picker !== null)
            chosenSpy.clear()
            recordSpy.clear()
            recordings.entries = []
            recordings.refreshed = 0
            root.picker.recordable = false
        }

        function cleanup() {
            root.picker.close()
            tryVerify(() => !root.picker.visible)
        }

        function choices() {
            const found = []
            const visit = item => {
                for (let at = 0; at < item.children.length; ++at) {
                    const child = item.children[at]
                    if (child.objectName === "recordingChoice")
                        found.push(child)
                    visit(child)
                }
            }
            visit(root.picker.contentItem)
            return found
        }

        function test_R12_itListsTheRecordingsOfThisPhoneAndRunsTheChosenOne() {
            recordings.entries = [
                { folder: "D:\\rec\\new", url: "file:///D:/rec/new", when: "2026-11-26 14:02", duration: "00:42",
                  operations: 214, thumbnail: "", broken: false },
                { folder: "D:\\rec\\old", url: "file:///D:/rec/old", when: "2026-11-25 22:40", duration: "12:08",
                  operations: 3012, thumbnail: "", broken: false }
            ]
            root.picker.ask()
            tryVerify(() => root.picker.opened)
            compare(recordings.refreshed, 1)
            compare(root.picker.title, "Run “R fire” on a recording")
            compare(root.picker.subtitle, "Pixel 8 Pro · 2 recording(s)")
            const rows = choices()
            compare(rows.length, 2)
            verify(rows[0].selected)
            compare(rows[1].detail, "12:08 · 3012 operation(s)")
            mouseClick(rows[1])
            verify(rows[1].selected)
            verify(!rows[0].selected)
            mouseClick(findChild(root.picker.footer, "accept"))
            tryVerify(() => !root.picker.visible)
            compare(chosenSpy.count, 1)
            compare(chosenSpy.signalArguments[0][0].toString(), "file:///D:/rec/old")
        }

        function test_R12_withNoRecordingsItSaysSoAndOffersToRecordOne() {
            root.picker.recordable = true
            root.picker.ask()
            tryVerify(() => root.picker.opened)
            verify(findChild(root.picker.contentItem, "recordingPickerEmpty").visible)
            verify(!findChild(root.picker.footer, "accept").enabled)
            const record = findChild(root.picker.footer, "alternative")
            verify(record.visible)
            mouseClick(record)
            tryVerify(() => !root.picker.visible)
            compare(recordSpy.count, 1)
            compare(chosenSpy.count, 0)
        }

        function test_R12_aBrokenRecordingIsShownButCannotBeChosen() {
            recordings.entries = [
                { folder: "D:\\rec\\bad", url: "file:///D:/rec/bad", when: "2026-11-26 14:02", broken: true,
                  reason: "session.json cannot be read", thumbnail: "" },
                { folder: "D:\\rec\\good", url: "file:///D:/rec/good", when: "2026-11-25 22:40", duration: "00:10",
                  operations: 3, thumbnail: "", broken: false }
            ]
            root.picker.ask()
            tryVerify(() => root.picker.opened)
            const rows = choices()
            compare(rows.length, 2)
            verify(!rows[0].enabled)
            compare(rows[0].detail, "session.json cannot be read")
            verify(rows[1].selected)
            compare(root.picker.chosen, "D:\\rec\\good")
        }
    }
}
