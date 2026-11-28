import QtQuick
import QtQuick.Dialogs
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

SettingRow {
    id: row

    property var folderSource: Recordings

    Row {
        spacing: Theme.space.sm

        Text {
            objectName: "folderPath"
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth, Theme.size.settingControl - choose.width - parent.spacing)
            textFormat: Text.PlainText
            text: row.folderSource.location
            elide: Text.ElideMiddle
            color: Theme.colors.textSecondary
            font: Theme.type.cap.font
            Accessible.role: Accessible.StaticText
            Accessible.name: text
        }

        Button {
            id: choose

            objectName: "chooseFolder"
            anchors.verticalCenter: parent.verticalCenter
            tiny: true
            tone: "ghost"
            text: qsTr("Change…")
            Accessible.name: qsTr("Change %1").arg(row.title)
            onClicked: {
                picker.currentFolder = row.folderSource.ensureLocation()
                picker.open()
            }
        }
    }

    FolderDialog {
        id: picker

        title: row.title
        currentFolder: row.folderSource.locationUrl
        onAccepted: row.commit(row.folderSource.folderOf(picker.selectedFolder))
    }
}
