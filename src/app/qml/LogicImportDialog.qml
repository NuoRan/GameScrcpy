pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons

Dialog {
    id: dialog

    property var urls: []
    property var files: []
    property var logic: []

    signal confirmed(var urls)
    signal keysChosen(var urls)

    function ask(found: var) {
        const urls = []
        const files = []
        const logic = []
        for (let at = 0; at < found.length; ++at) {
            const item = found[at]
            urls.push(item.url)
            files.push(item.file)
            const listed = item.logic ?? []
            for (let file = 0; file < listed.length; ++file)
                logic.push(String(listed[file]))
        }
        dialog.urls = urls
        dialog.files = files
        dialog.logic = logic
        dialog.open()
    }

    objectName: "logicImportDialog"
    iconName: "workflow"
    tone: "violet"
    implicitWidth: Theme.size.mcpConfirmDialog
    title: qsTr("This profile has logic")
    subtitle: dialog.files.join(qsTr(", ", "list separator"))
    acceptText: qsTr("Import and turn on the logic")
    rejectText: ""
    alternativeText: qsTr("Import only the keys")
    alternativeBeside: true
    onAccepted: dialog.confirmed(dialog.urls)
    onAlternativeChosen: dialog.keysChosen(dialog.urls)

    Column {
        width: parent.width
        spacing: Theme.space.sm - Theme.space.xxs

        Repeater {
            model: dialog.logic

            delegate: Row {
                id: logicFile

                required property string modelData

                spacing: Theme.space.sm

                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    name: "doc"
                    color: Theme.colors.textTertiary
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: logicFile.modelData
                    color: Theme.colors.textPrimary
                    font: Theme.type.mono.font
                }
            }
        }

        Text {
            width: parent.width
            topPadding: dialog.logic.length > 0 ? Theme.space.xs : 0
            textFormat: Text.PlainText
            text: qsTr("Logic can tap the screen and read the picture by itself.")
            color: Theme.colors.textSecondary
            font: Theme.type.cap.font
            wrapMode: Text.Wrap
        }
    }
}
