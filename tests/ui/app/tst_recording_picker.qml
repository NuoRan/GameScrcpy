import QtQuick
import QtTest
import QtQuick.Dialogs
import GameScrcpy.App

Item {
    id: root

    width: 400
    height: 300

    property var picker: null

    Component.onCompleted: {
        const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/RecordingPicker.qml"))
        picker = component.createObject(root)
    }

    TestCase {
        name: "RecordingPicker"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            verify(root.picker !== null)
            DialogFolders.clear()
        }

        function test_R10_theRecordingPickerAsksForAFileWithTheRecordingExtensions() {
            const picker = root.picker
            compare(picker.title, "Choose a recording")
            compare(picker.fileMode, FileDialog.OpenFile)
            compare(picker.nameFilters.length, 1)
            verify(picker.nameFilters[0].indexOf("*.media") >= 0)
            verify(picker.nameFilters[0].indexOf("session.json") >= 0)
        }

        function test_R10_theRecordingPickerKeepsItsFolderForNextTime() {
            const picker = root.picker
            picker.ask("file:///D:/Games/recordings")
            compare(DialogFolders.opened.length, 1)
            compare(DialogFolders.opened[0].purpose, "recordings")
            compare(picker.currentFolder.toString(), "file:///D:/Games/recordings")
        }
    }
}
