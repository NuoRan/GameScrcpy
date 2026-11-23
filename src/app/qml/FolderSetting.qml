import QtQuick
import QtQuick.Dialogs
import GameScrcpy.Controls
import GameScrcpy.App

SettingRow {
    id: row

    property var folderSource: Recordings

    fact: row.folderSource.location

    Button {
        objectName: "chooseFolder"
        text: qsTr("Change…")
        onClicked: {
            picker.currentFolder = row.folderSource.ensureLocation()
            picker.open()
        }
    }

    FolderDialog {
        id: picker

        title: row.title
        currentFolder: row.folderSource.locationUrl
        onAccepted: row.commit(row.folderSource.folderOf(picker.selectedFolder))
    }
}
