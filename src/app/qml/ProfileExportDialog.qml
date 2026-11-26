pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Dialogs
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls
import GameScrcpy.App

Dialog {
    id: dialog

    property string profileId
    property string profileName
    property var choices: []
    property int chosen: 0
    property bool withLogic: true
    property bool withVision: true
    property int ticket: -1
    property string failure
    readonly property var current: choices[chosen] ?? null
    readonly property bool bundles: current !== null && current.kind !== "converter"
    readonly property var stats: ProfileLibrary.stats[profileId] ?? ({})

    signal finished(bool ok, string message)

    function start(entry: var) {
        dialog.profileId = entry.id
        dialog.profileName = entry.name
        dialog.choices = ProfileExport.choices(entry.id)
        dialog.chosen = 0
        dialog.withLogic = true
        dialog.withVision = true
        dialog.failure = ""
        dialog.ticket = -1
        if (dialog.choices.length === 0) {
            dialog.finished(false, qsTr("%1 cannot be exported.").arg(entry.name))
            return
        }
        dialog.open()
    }

    function noteOf(choice: var): string {
        switch (choice.kind) {
        case "profile":
            return qsTr("%1 · imports directly").arg(choice.detail)
        case "extension":
            return qsTr("%1 · whoever installs it gets this profile").arg(choice.detail)
        }
        return qsTr("%1 · for other mirroring tools").arg(choice.detail)
    }

    function save(file: url) {
        const result = ProfileExport.exportAs(dialog.profileId, dialog.current.format, file,
                                              dialog.bundles && dialog.withLogic, dialog.bundles && dialog.withVision)
        if (result.pending === true) {
            dialog.ticket = result.ticket
            return
        }
        if (result.ok === true)
            dialog.finished(true, qsTr("Exported %1").arg(dialog.profileName))
        else
            dialog.finished(false, result.problem ?? qsTr("Could not export %1.").arg(dialog.profileName))
    }

    objectName: "profileExportDialog"
    title: qsTr("Export %1").arg(dialog.profileName)
    subtitle: [dialog.stats.controls !== undefined ? qsTr("%n key(s)", "", dialog.stats.controls) : "",
               (dialog.stats.logicFiles ?? 0) > 0 ? qsTr("%n logic file(s)", "", dialog.stats.logicFiles) : "",
               (dialog.stats.resources ?? 0) > 0 ? qsTr("%n vision resource(s)", "", dialog.stats.resources) : ""]
              .filter(part => part !== "").join(" · ")
    iconName: "share"
    tone: "orange"
    implicitWidth: Theme.size.sheetWidth
    acceptText: qsTr("Export…")
    acceptEnabled: dialog.current !== null
    onAccepted: {
        DialogFolders.apply(saveDialog, "profiles")
        saveDialog.selectedFile = ProfileLibrary.exportName(dialog.profileId)
        saveDialog.open()
    }

    Connections {
        target: ProfileExport

        function onExported(ok: bool, message: string) {
            if (dialog.ticket < 0)
                return
            dialog.ticket = -1
            dialog.finished(ok, message)
        }
    }

    Column {
        width: dialog.availableWidth
        spacing: Theme.space.sm

        Repeater {
            model: dialog.choices

            delegate: T.AbstractButton {
                id: choice

                required property var modelData
                required property int index
                readonly property bool selected: index === dialog.chosen

                objectName: "exportChoice"
                width: parent ? parent.width : implicitWidth
                implicitHeight: choiceRow.implicitHeight + 2 * Theme.space.md
                hoverEnabled: true
                focusPolicy: Qt.StrongFocus
                checked: selected
                Accessible.role: Accessible.RadioButton
                Accessible.name: modelData.title
                Accessible.description: dialog.noteOf(modelData)
                Accessible.checkable: true
                Accessible.checked: selected
                Keys.onReturnPressed: choice.clicked()
                Keys.onEnterPressed: choice.clicked()
                onClicked: dialog.chosen = index

                background: Rectangle {
                    id: choiceFace

                    radius: Theme.radius.lg
                    color: choice.selected ? Theme.colors.accentSubtle : Theme.colors.bgRaised
                    border.width: Theme.size.stroke
                    border.color: choice.selected ? Theme.colors.accent
                                  : choice.hovered ? Theme.colors.strokeStrong : Theme.colors.strokeDefault

                    FocusRing {
                        visible: choice.visualFocus
                        baseRadius: choiceFace.radius
                    }
                }

                contentItem: Item {
                    Row {
                        id: choiceRow

                        x: Theme.space.md
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width - 2 * Theme.space.md
                        spacing: Theme.space.md

                        Tile {
                            anchors.verticalCenter: parent.verticalCenter
                            iconName: choice.modelData.kind === "extension" ? "puzzle"
                                      : choice.modelData.kind === "converter" ? "file" : "layers"
                            tone: choice.modelData.kind === "extension" ? "teal"
                                  : choice.modelData.kind === "converter" ? "azure" : "orange"
                        }

                        Column {
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width - Theme.size.tile - parent.spacing
                            spacing: Theme.space.xxs

                            Text {
                                width: parent.width
                                textFormat: Text.PlainText
                                text: choice.modelData.title
                                color: Theme.colors.textPrimary
                                font.pixelSize: Theme.type.label.size
                                font.weight: Theme.type.label.weight
                                elide: Text.ElideRight
                            }

                            Text {
                                width: parent.width
                                textFormat: Text.PlainText
                                text: dialog.noteOf(choice.modelData)
                                color: Theme.colors.textTertiary
                                font.pixelSize: Theme.type.caption.size
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
            }
        }

        Row {
            topPadding: Theme.space.sm
            spacing: Theme.space.xl
            visible: dialog.bundles && ((dialog.stats.logicFiles ?? 1) > 0 || (dialog.stats.resources ?? 1) > 0)

            Checkbox {
                objectName: "exportWithLogic"
                visible: (dialog.stats.logicFiles ?? 1) > 0
                text: qsTr("Include the logic")
                checkState: dialog.withLogic ? Qt.Checked : Qt.Unchecked
                onToggled: checked => dialog.withLogic = checked
            }

            Checkbox {
                objectName: "exportWithVision"
                visible: (dialog.stats.resources ?? 1) > 0
                text: qsTr("Include the vision resources")
                checkState: dialog.withVision ? Qt.Checked : Qt.Unchecked
                onToggled: checked => dialog.withVision = checked
            }
        }
    }

    FileDialog {
        id: saveDialog

        title: qsTr("Export %1").arg(dialog.profileName)
        fileMode: FileDialog.SaveFile
        defaultSuffix: dialog.current !== null ? dialog.current.suffix : ""
        nameFilters: dialog.current !== null
                     ? [qsTr("%1 (*.%2)").arg(dialog.current.title).arg(dialog.current.suffix)] : []
        onAccepted: {
            DialogFolders.remember(saveDialog, "profiles")
            dialog.save(saveDialog.selectedFile)
        }
    }
}
