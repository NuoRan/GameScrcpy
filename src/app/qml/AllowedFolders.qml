pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Column {
    id: allowed

    required property string owner
    readonly property var folders: FileAccess.folders[allowed.owner] ?? []

    objectName: "allowedFolders"
    width: parent ? parent.width : 0
    visible: allowed.folders.length > 0

    Repeater {
        model: allowed.folders

        delegate: SettingsRow {
            id: folderRow

            required property var modelData
            required property int index

            objectName: "allowedFolder"
            width: allowed.width
            divider: folderRow.index > 0
            title: [folderRow.modelData.name ?? "", folderRow.modelData.purpose ?? ""]
                   .filter(part => part !== "").join(" · ")
            note: folderRow.modelData.path ?? ""

            Icon {
                name: "folder"
                color: Theme.colors.textTertiary
            }

            Button {
                objectName: "forgetFolder"
                tiny: true
                tone: "ghost"
                iconName: "unlink"
                text: qsTr("Take back")
                Accessible.description: folderRow.modelData.path ?? ""
                onClicked: FileAccess.forgetFolder(allowed.owner, folderRow.modelData.name ?? "")
            }
        }
    }
}
