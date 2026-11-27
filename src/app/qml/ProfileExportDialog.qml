pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Dialogs
import QtQuick.Templates as T
import GameScrcpy.Theme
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
    implicitWidth: Theme.size.exportDialog
    acceptText: qsTr("Export…")
    acceptEnabled: dialog.current !== null
    onAccepted: {
        DialogFolders.apply(saveDialog, "profiles")
        const native = ProfileLibrary.exportName(dialog.profileId)
        const dot = native.lastIndexOf(".")
        const base = dot > 0 ? native.slice(0, dot) : native
        const suffix = dialog.current !== null ? dialog.current.suffix : ""
        saveDialog.selectedFile = suffix !== "" ? base + "." + suffix : native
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

            delegate: ChoiceCard {
                id: choice

                required property var modelData
                required property int index

                objectName: "exportChoice"
                width: parent ? parent.width : implicitWidth
                selected: index === dialog.chosen
                iconName: choice.modelData.kind === "extension" ? "puzzle"
                          : choice.modelData.kind === "converter" ? "list" : "layers"
                text: choice.modelData.title
                detail: dialog.noteOf(choice.modelData)
                onClicked: dialog.chosen = index
            }
        }

        Row {
            topPadding: Theme.space.xs
            spacing: Theme.space.lg + Theme.space.xxs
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
