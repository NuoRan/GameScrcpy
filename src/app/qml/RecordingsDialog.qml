pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Dialogs
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Dialog {
    id: dialog

    property string serial
    property var entries: []
    property int ticket: 0
    property bool loading: false
    property var trashing: ({})
    readonly property real bodyLimit: (parent ? parent.height : 0) - 2 * Theme.space.x4 - implicitHeaderHeight
                                      - implicitFooterHeight - topPadding - bottomPadding

    signal chosen(string folder, string serial)
    signal notified(string message, string icon)

    function show(serial: string) {
        dialog.serial = serial
        dialog.entries = []
        dialog.loading = true
        dialog.ticket = DeviceManager.listRecordings(serial)
        dialog.open()
    }

    function choose(entry: var) {
        if (entry.broken === true)
            return
        dialog.close()
        dialog.chosen(entry.folder ?? "", entry.serial ?? "")
    }

    function askTrash(entry: var) {
        dialog.trashing = entry
        trashConfirm.open()
    }

    function exportAs(entry: var, exporter: var) {
        exportPicker.entry = entry
        exportPicker.exporter = exporter
        DialogFolders.apply(exportPicker, "recordings")
        exportPicker.open()
    }

    function convertAs(entry: var, converter: var) {
        convertExport.start(converter, entry.folder ?? "", entry.name ?? "")
    }

    function trash() {
        const entry = dialog.trashing
        const problem = Recordings.moveToTrash(entry.folder ?? "")
        if (problem !== "") {
            dialog.notified(problem, "triangle-alert")
            return
        }
        dialog.entries = dialog.entries.filter(item => item.folder !== entry.folder)
        dialog.notified(qsTr("Moved the recording to the Recycle Bin"), "trash-2")
    }

    objectName: "recordingsDialog"
    iconName: "history"
    tone: "orange"
    implicitWidth: Theme.size.recordingsDialog
    title: qsTr("Recordings")
    subtitle: dialog.loading ? "" : qsTr("%n recording(s)", "", dialog.entries.length)
    acceptText: qsTr("Done")
    rejectText: ""
    alternativeText: qsTr("Open the recordings folder")
    alternativeIcon: "folder"
    alternativeCloses: false
    onAlternativeChosen: Qt.openUrlExternally(Recordings.locationUrl)

    Flickable {
        id: scroller

        width: dialog.availableWidth
        height: implicitHeight
        implicitHeight: dialog.bodyLimit > 0 ? Math.min(list.implicitHeight, dialog.bodyLimit) : list.implicitHeight
        contentWidth: width
        contentHeight: list.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        T.ScrollBar.vertical: ScrollBar {}

        Column {
            id: list

            objectName: "recordingsList"
            width: scroller.width
            spacing: Theme.space.sm

            Text {
                objectName: "recordingsState"
                width: parent.width
                visible: dialog.loading || dialog.entries.length === 0
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: dialog.loading ? qsTr("Reading the recordings…")
                                     : qsTr("No recordings of this phone yet — start one with Record on the toolbar.")
                color: Theme.colors.textSecondary
                font: Theme.type.text13.font
            }

            Repeater {
                model: dialog.entries

                delegate: RecordingRow {}
            }
        }
    }

    Connections {
        target: Recordings

        function onRecordingsListed(ticket: int, recordings: var) {
            if (ticket !== dialog.ticket)
                return
            dialog.entries = recordings
            dialog.loading = false
        }
    }

    FileDialog {
        id: exportPicker

        property var entry: ({})
        property var exporter: ({})

        objectName: "recordingExportPicker"
        title: qsTr("Export the recording as %1").arg(exportPicker.exporter.title ?? "")
        fileMode: FileDialog.SaveFile
        defaultSuffix: exportPicker.exporter.suffix ?? ""
        nameFilters: [qsTr("%1 files (*.%2)").arg(exportPicker.exporter.title ?? "").arg(exportPicker.exporter.suffix ?? "")]
        onAccepted: {
            DialogFolders.remember(exportPicker, "recordings")
            Recordings.exportWith(exportPicker.entry.folder ?? "", exportPicker.entry.serial ?? "",
                                  exportPicker.exporter.key ?? "", exportPicker.selectedFile)
            dialog.notified(qsTr("Exporting the recording as %1…").arg(exportPicker.exporter.title ?? ""), "share")
        }
    }

    ConvertExportDialog {
        id: convertExport

        onFinished: (ok, message) => dialog.notified(message, ok ? "check" : "triangle-alert")
    }

    Dialog {
        id: trashConfirm

        objectName: "recordingTrashConfirm"
        iconName: "trash"
        tone: "danger"
        implicitWidth: Theme.size.smallDialog
        title: qsTr("Move this recording to the Recycle Bin?")
        subtitle: qsTr("%1 · %2").arg(dialog.trashing.when ?? "").arg(dialog.trashing.size ?? "")
        acceptText: qsTr("Move to the Recycle Bin")
        danger: true
        onAccepted: dialog.trash()
    }

    component RecordingRow: T.AbstractButton {
        id: row

        required property var modelData
        readonly property string thumbnail: row.modelData.thumbnail ?? ""
        readonly property bool broken: row.modelData.broken === true
        readonly property bool incomplete: row.modelData.truncated === true

        objectName: "recordingRow"
        width: parent ? parent.width : implicitWidth
        implicitHeight: implicitContentHeight + topPadding + bottomPadding
        verticalPadding: Theme.space.sm + Theme.space.xxs
        horizontalPadding: Theme.space.md
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        Accessible.name: row.modelData.when ?? ""
        Accessible.description: details.text
        onClicked: dialog.choose(row.modelData)

        background: Item {
            GlassPanel {
                anchors.fill: parent
                level: GlassPanel.Card
                radius: Theme.radius.lg
                hovered: row.hovered && !row.broken
            }

            FocusRing {
                visible: row.visualFocus
                baseRadius: Theme.radius.lg
            }
        }

        contentItem: Row {
            spacing: Theme.space.md

            Rectangle {
                id: picture

                anchors.verticalCenter: parent.verticalCenter
                width: Theme.size.recordingThumbWidth
                height: Theme.size.recordingThumbHeight
                radius: Theme.radius.sm
                color: Theme.colors.videoBackdrop
                clip: true

                ThumbnailView {
                    objectName: "recordingRowThumbnail"
                    anchors.fill: parent
                    visible: row.thumbnail !== ""
                    radius: Theme.radius.sm
                    source: row.thumbnail
                }

                Icon {
                    anchors.centerIn: parent
                    visible: row.thumbnail === ""
                    name: row.broken ? "alert" : "monplay"
                    color: row.broken ? Theme.colors.warningText : Theme.glass.onPictureText
                }
            }

            Column {
                anchors.verticalCenter: parent.verticalCenter
                width: Math.max(0, row.availableWidth - picture.width - actions.width - 2 * Theme.space.md)

                Text {
                    objectName: "recordingRowWhen"
                    width: parent.width
                    textFormat: Text.PlainText
                    text: row.modelData.when ?? ""
                    elide: Text.ElideRight
                    color: Theme.colors.textPrimary
                    font: Theme.type.label.figures
                }

                Text {
                    id: details

                    objectName: "recordingRowDetails"
                    width: parent.width
                    textFormat: Text.PlainText
                    text: row.broken ? (row.modelData.reason ?? "")
                                     : [row.modelData.duration ?? "", row.modelData.size ?? "",
                                        qsTr("%n operation(s)", "", row.modelData.operations ?? 0),
                                        row.modelData.profileName ?? ""].filter(part => part !== "").join(" · ")
                    elide: Text.ElideRight
                    color: row.broken ? Theme.colors.dangerText : Theme.colors.textTertiary
                    font: Theme.type.cap.figures
                }

                Text {
                    objectName: "recordingRowIncomplete"
                    width: parent.width
                    visible: row.incomplete
                    textFormat: Text.PlainText
                    text: qsTr("The recording is incomplete")
                    elide: Text.ElideRight
                    color: Theme.colors.warningText
                    font: Theme.type.cap.font
                }
            }

            Row {
                id: actions

                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.xs
                readonly property bool shown: row.hovered || rowMenu.visible || row.visualFocus
                                              || openButton.activeFocus || showButton.activeFocus || more.activeFocus

                opacity: actions.shown ? 1 : 0
                enabled: actions.shown

                Button {
                    id: openButton

                    objectName: "recordingRowOpen"
                    tiny: true
                    text: qsTr("Open")
                    enabled: !row.broken
                    onClicked: dialog.choose(row.modelData)
                }

                Button {
                    id: showButton

                    objectName: "recordingRowShow"
                    tiny: true
                    tone: "ghost"
                    iconName: "folder"
                    toolTip: qsTr("Show in folder")
                    onClicked: Recordings.showInFolder(row.modelData.folder ?? "")
                }

                Button {
                    id: more

                    objectName: "recordingRowMore"
                    tiny: true
                    tone: "ghost"
                    iconName: "dots"
                    toolTip: qsTr("More")
                    onClicked: rowMenu.open()

                    Menu {
                        id: rowMenu

                        x: more.width - width
                        y: more.height + Theme.space.xs

                        Instantiator {
                            model: Recordings.exporters

                            delegate: MenuItem {
                                id: exportItem

                                required property var modelData

                                objectName: "recordingRowExport"
                                iconName: "share"
                                text: qsTr("Export as %1…").arg(exportItem.modelData.title ?? "")
                                shortcut: exportItem.modelData.extensionName ?? ""
                                enabled: !row.broken
                                onTriggered: dialog.exportAs(row.modelData, exportItem.modelData)
                            }

                            onObjectAdded: (index, object) => rowMenu.insertItem(index, object as Item)
                            onObjectRemoved: (index, object) => rowMenu.removeItem(object as Item)
                        }

                        ConvertMenuItems {
                            menu: rowMenu
                            format: "recording"
                            before: trashItem
                            usable: !row.broken
                            onPicked: converter => dialog.convertAs(row.modelData, converter)
                        }

                        MenuItem {
                            id: trashItem

                            objectName: "recordingRowTrash"
                            iconName: "trash"
                            danger: true
                            text: qsTr("Move to the Recycle Bin…")
                            onTriggered: dialog.askTrash(row.modelData)
                        }
                    }
                }
            }
        }
    }
}
