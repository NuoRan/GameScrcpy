pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls

Dialog {
    id: dialog

    property string profileName
    property string extensionName

    objectName: "restoreDialog"
    iconName: "reset"
    tone: "danger"
    implicitWidth: Theme.size.smallDialog
    title: qsTr("Restore the original from the extension?")
    subtitle: dialog.profileName
    acceptText: qsTr("Restore")
    danger: true

    Text {
        width: parent.width
        textFormat: Text.PlainText
        text: qsTr("Your changes to this profile are removed, and it goes back to how %1 provides it. This cannot be undone.")
              .arg(dialog.extensionName)
        color: Theme.colors.textSecondary
        font: Theme.type.text13.font
        wrapMode: Text.Wrap
    }
}
