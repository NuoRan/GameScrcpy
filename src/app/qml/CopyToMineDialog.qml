pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Dialog {
    id: dialog

    property string kind
    property string source
    property string sourceName
    property bool nameEditable: false

    signal confirmed(string kind, string source, string name)

    function ask(copyKind: string, copySource: string, copyName: string) {
        dialog.kind = copyKind
        dialog.source = copySource
        dialog.sourceName = copyName
        nameField.text = dialog.nameEditable ? qsTr("%1 (mine)").arg(copyName) : copyName
        dialog.open()
    }

    objectName: "copyToMineDialog"
    iconName: "copy"
    tone: "slate"
    implicitWidth: Theme.size.smallDialog
    title: qsTr("Copy to mine")
    subtitle: dialog.sourceName
    acceptText: qsTr("Copy")
    acceptEnabled: !dialog.nameEditable || nameField.text.trim() !== ""
    onAccepted: dialog.confirmed(dialog.kind, dialog.source,
                                 dialog.nameEditable ? nameField.text.trim() : dialog.sourceName)

    Column {
        objectName: "copyToMineBody"
        width: parent.width
        spacing: Theme.space.md

        TextField {
            id: nameField

            objectName: "copyToMineName"
            width: parent.width
            visible: dialog.nameEditable
            maximumLength: ProfileLibrary.nameLimit
            selectByMouse: true
            Accessible.name: qsTr("Name")
            onAccepted: {
                if (dialog.acceptEnabled)
                    dialog.accept()
            }
        }

        Text {
            objectName: "copyToMineWarning"
            width: parent.width
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: qsTr("After copying, its code runs in GameScrcpy and can do what your own logic can do.")
            color: Theme.colors.textSecondary
            font: Theme.type.text13.font
        }
    }
}
