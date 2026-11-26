pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Dialog {
    id: dialog

    property string profileId
    property string current
    property string problem
    readonly property string wanted: nameField.text.trim()
    readonly property bool taken: dialog.wanted !== "" && dialog.wanted !== dialog.current
                                  && ProfileLibrary.entries.some(entry => entry.name === dialog.wanted)
    readonly property bool ready: dialog.wanted !== "" && dialog.wanted !== dialog.current && !dialog.taken

    function start(wanted: string, name: string) {
        dialog.profileId = wanted
        dialog.current = name
        dialog.problem = ""
        nameField.text = name
        dialog.open()
        nameField.selectAll()
        nameField.forceActiveFocus()
    }

    function submit() {
        if (!dialog.ready)
            return
        if (ProfileLibrary.rename(dialog.profileId, nameField.text)) {
            dialog.close()
            return
        }
        dialog.problem = ProfileLibrary.lastWriteBusy() ? qsTr("Not saved: another program is using the file")
                                                        : qsTr("Could not rename %1.").arg(dialog.current)
    }

    objectName: "renameProfileDialog"
    iconName: "pencil"
    tone: "slate"
    implicitWidth: Theme.size.smallDialog
    title: qsTr("Rename")
    subtitle: dialog.current
    acceptText: qsTr("Rename")
    acceptEnabled: dialog.ready
    acceptCloses: false
    onAcceptWanted: dialog.submit()

    Column {
        width: dialog.availableWidth
        spacing: Theme.space.sm - Theme.space.xxs

        TextField {
            id: nameField

            objectName: "renameProfileName"
            width: parent.width
            maximumLength: 64
            selectByMouse: true
            errorText: dialog.taken ? qsTr("A profile with this name exists") : dialog.problem
            Accessible.name: qsTr("Name")
            onTextEdited: dialog.problem = ""
            onAccepted: dialog.submit()
        }
    }
}
