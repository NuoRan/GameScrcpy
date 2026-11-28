pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Dialog {
    id: dialog

    property string serial
    property var session: null
    property string profileName
    property string problem

    function start(name: string) {
        dialog.profileName = name
        dialog.problem = ""
        nameField.text = ProfileLibrary.copyName(name)
        dialog.open()
        nameField.selectAll()
        nameField.forceActiveFocus()
    }

    function save() {
        if (nameField.text.trim() === "")
            return
        if (dialog.session !== null) {
            const outcome = dialog.session.saveAs(nameField.text)
            if (outcome.ok === true)
                dialog.close()
            else
                dialog.problem = (outcome.problem ?? "") !== "" ? outcome.problem : qsTr("The profile could not be saved.")
            return
        }
        if (DeviceManager.saveEditingAs(dialog.serial, nameField.text))
            dialog.close()
        else
            dialog.problem = qsTr("The profile could not be saved.")
    }

    objectName: "saveAsDialog"
    iconName: "copy"
    tone: "slate"
    implicitWidth: Theme.size.smallDialog
    title: qsTr("Save as")
    subtitle: dialog.profileName
    acceptText: qsTr("Save")
    acceptEnabled: nameField.text.trim() !== ""
    acceptCloses: false
    onAcceptWanted: dialog.save()

    Column {
        width: dialog.availableWidth
        spacing: Theme.space.sm - Theme.space.xxs

        Text {
            textFormat: Text.PlainText
            text: qsTr("Name")
            color: Theme.colors.textSecondary
            font: Theme.type.cap.font
        }

        TextField {
            id: nameField

            objectName: "saveAsName"
            width: parent.width
            maximumLength: 64
            selectByMouse: true
            errorText: dialog.problem
            Accessible.name: qsTr("Name")
            onTextEdited: dialog.problem = ""
            onAccepted: dialog.save()
        }
    }
}
