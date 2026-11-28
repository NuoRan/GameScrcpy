pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Dialog {
    id: dialog

    property var info: ({})
    property int testTicket: 0
    readonly property var testProfiles: {
        const usable = ProfileLibrary.entries.filter(entry => entry.logic === true && entry.folder === true)
        const used = dialog.info.profileId ?? ""
        return usable.filter(entry => entry.id === used).concat(usable.filter(entry => entry.id !== used))
    }
    readonly property var frames: dialog.info.thumbnails ?? []
    readonly property int frameSlots: 6
    readonly property real frameWidth: Math.floor((frameRow.width - (dialog.frameSlots - 1) * frameRow.spacing)
                                                  / dialog.frameSlots)
    readonly property string details: [dialog.info.phone ?? "",
                                       (dialog.info.width ?? 0) > 0
                                       ? qsTr("%1 × %2").arg(dialog.info.width).arg(dialog.info.height) : "",
                                       dialog.info.size ?? "",
                                       qsTr("%n operation(s)", "", dialog.info.operations ?? 0)]
                                      .filter(part => part !== "").join(" · ")

    signal notified(string message, string icon)

    function show(shown: var) {
        dialog.info = shown
        dialog.open()
    }

    function exportVideo() {
        Recordings.exportVideo(dialog.info.folder ?? "", dialog.info.serial ?? "")
    }

    function exportSound() {
        Recordings.exportSound(dialog.info.folder ?? "", dialog.info.serial ?? "")
    }

    function exportWith(exporter: var) {
        dialog.close()
        exportPicker.exporter = exporter
        DialogFolders.apply(exportPicker, "recordings")
        exportPicker.open()
    }

    function testLogic() {
        const problem = DeviceManager.testOnRecording(dialog.info.serial ?? "", dialog.info.profileId ?? "",
                                                      dialog.info.folder ?? "")
        if (problem !== "")
            dialog.notified(problem, "alert")
    }

    function toast(text: string, tone: string, task: string) {
        if (notice.visible)
            notice.close()
        notice.task = task
        notice.actionText = task !== "" ? qsTr("Open") : ""
        notice.show(text, tone)
    }

    function turnIntoBlueprint() {
        dialog.close()
        const made = Recordings.turnIntoTask(dialog.info.folder ?? "", dialog.info.profileId ?? "")
        if (made.ok === true)
            dialog.toast(made.text, "ok", made.task)
        else
            dialog.notified(made.text ?? "", "alert")
    }

    function chooseTestProfile() {
        dialog.close()
        testPicker.open()
    }

    function saveTest(profile: var) {
        testPicker.close()
        dialog.testTicket = Recordings.saveAsTest(dialog.info.folder ?? "", profile.id)
        dialog.toast(qsTr("Running %1 on the recording…").arg(profile.name), "info", "")
    }

    objectName: "recordingDialog"
    iconName: "record"
    tone: "danger"
    implicitWidth: Theme.size.recordingDialog
    title: qsTr("Recording finished · %1").arg(dialog.info.duration ?? "")
    subtitle: dialog.details
    acceptText: qsTr("Export video")
    rejectText: qsTr("Later")
    alternativeText: qsTr("Show in folder")
    alternativeIcon: "folder"
    onAccepted: dialog.exportVideo()
    onAlternativeChosen: Recordings.showInFolder(dialog.info.folder ?? "")

    component DestCard: T.AbstractButton {
        id: card

        property string iconName
        property string tone
        property string description

        Layout.fillWidth: true
        implicitHeight: Theme.size.tile + 2 * Theme.space.md
        hoverEnabled: true
        opacity: enabled ? 1 : Theme.disabledOpacity
        Accessible.name: card.text
        Accessible.description: card.description

        background: Item {
            GlassPanel {
                anchors.fill: parent
                level: GlassPanel.Card
                radius: Theme.radius.lg
                hovered: card.hovered
            }

            FocusRing {
                visible: card.visualFocus
                baseRadius: Theme.radius.lg
            }
        }

        contentItem: Item {
            Column {
                x: Theme.space.md
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.xxs

                Row {
                    spacing: Theme.space.sm + Theme.space.xxs

                    Tile {
                        anchors.verticalCenter: parent.verticalCenter
                        iconName: card.iconName
                        tone: card.tone
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: card.text
                        color: Theme.colors.textPrimary
                        font: Theme.type.label.font
                    }
                }

                Text {
                    objectName: "cardReason"
                    visible: !card.enabled && card.description !== ""
                    width: card.width - 2 * Theme.space.md
                    textFormat: Text.PlainText
                    text: card.description
                    elide: Text.ElideRight
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                }
            }
        }

        Tooltip {
            text: card.description
            wanted: card.hovered && card.description !== ""
        }
    }

    Column {
        width: parent.width
        spacing: Theme.space.md + Theme.space.xxs

        InlineAlert {
            objectName: "recordingProblem"
            width: parent.width
            readonly property string problem: dialog.info.problem ?? ""
            readonly property string note: dialog.info.note ?? ""

            visible: problem !== "" || note !== ""
            compact: true
            tone: problem !== "" ? "bad" : "warn"
            title: problem !== "" ? problem : note
            detail: problem !== "" ? note : ""
            technicalDetail: dialog.info.problemDetail ?? ""
        }

        Row {
            id: frameRow

            objectName: "recordingFrames"
            width: parent.width
            visible: dialog.frames.length > 0
            spacing: Theme.space.xs

            Repeater {
                model: dialog.frames.slice(0, dialog.frameSlots)

                delegate: ThumbnailView {
                    required property var modelData

                    width: dialog.frameWidth
                    height: Theme.size.recordingFrame
                    radius: Theme.radius.sm
                    image: modelData
                }
            }
        }

        GridLayout {
            width: parent.width
            columns: 2
            columnSpacing: Theme.space.sm + Theme.space.xxs
            rowSpacing: Theme.space.sm + Theme.space.xxs

            DestCard {
                objectName: "exportCard"
                iconName: "monplay"
                tone: "orange"
                text: qsTr("Export video")
                description: qsTr("Makes an MP4 straight from the recorded stream, without encoding it again.")
                onClicked: {
                    dialog.close()
                    dialog.exportVideo()
                }
            }

            DestCard {
                objectName: "testCard"
                iconName: "flask"
                tone: "teal"
                text: qsTr("Try in logic")
                description: (dialog.info.profileName ?? "") !== ""
                             ? qsTr("Runs the logic of %1 on this recording, vision included, without the phone.")
                               .arg(dialog.info.profileName)
                             : qsTr("No profile was in use while recording.")
                enabled: (dialog.info.profileId ?? "") !== ""
                onClicked: {
                    dialog.close()
                    dialog.testLogic()
                }
            }

            DestCard {
                objectName: "turnIntoBlueprint"
                iconName: "workflow"
                tone: "violet"
                text: qsTr("Turn into blueprint")
                description: qsTr("Makes a task whose blueprint repeats what you did in the recording.")
                onClicked: dialog.turnIntoBlueprint()
            }

            DestCard {
                objectName: "saveAsTest"
                iconName: "check"
                tone: "lime"
                text: qsTr("Save as test")
                description: qsTr("Keeps the recording with a profile and checks its logic against it.")
                onClicked: dialog.chooseTestProfile()
            }
        }

        Row {
            visible: (dialog.info.sound ?? false) === true || Recordings.exporters.length > 0
                     || convertItems.choices.length > 0
            spacing: Theme.space.xs

            Button {
                objectName: "saveSound"
                visible: (dialog.info.sound ?? false) === true
                tiny: true
                tone: "ghost"
                iconName: "vol"
                text: qsTr("Save the sound only…")
                onClicked: dialog.exportSound()
            }

            Button {
                id: moreButton

                objectName: "recordingMore"
                visible: Recordings.exporters.length > 0 || convertItems.choices.length > 0
                tiny: true
                tone: "ghost"
                iconName: "share"
                text: qsTr("Export as…")
                onClicked: moreMenu.open()

                Menu {
                    id: moreMenu

                    y: moreButton.height + Theme.space.xs

                    Instantiator {
                        model: Recordings.exporters

                        delegate: MenuItem {
                            id: exportItem

                            required property var modelData

                            objectName: "recordingExport"
                            iconName: "share"
                            text: qsTr("Export as %1…").arg(exportItem.modelData.title ?? "")
                            shortcut: exportItem.modelData.extensionName ?? ""
                            onTriggered: dialog.exportWith(exportItem.modelData)
                        }

                        onObjectAdded: (index, object) => moreMenu.insertItem(index, object as Item)
                        onObjectRemoved: (index, object) => moreMenu.removeItem(object as Item)
                    }

                    ConvertMenuItems {
                        id: convertItems

                        menu: moreMenu
                        format: "recording"
                        onPicked: converter => {
                            dialog.close()
                            convertExport.start(converter, dialog.info.folder ?? "", dialog.info.name ?? "")
                        }
                    }
                }
            }
        }
    }

    Connections {
        target: Recordings

        function onTestSaved(ticket: int, ok: bool, text: string) {
            if (ticket !== dialog.testTicket)
                return
            dialog.testTicket = 0
            if (ok) {
                dialog.toast(text, "ok", "")
                return
            }
            if (notice.visible)
                notice.close()
            dialog.notified(text, "alert")
        }
    }

    ConvertExportDialog {
        id: convertExport

        onFinished: (ok, message) => dialog.notified(message, ok ? "check" : "alert")
    }

    FileDialog {
        id: exportPicker

        property var exporter: ({})

        objectName: "recordingExportPicker"
        title: qsTr("Export the recording as %1").arg(exportPicker.exporter.title ?? "")
        fileMode: FileDialog.SaveFile
        defaultSuffix: exportPicker.exporter.suffix ?? ""
        nameFilters: [qsTr("%1 files (*.%2)").arg(exportPicker.exporter.title ?? "").arg(exportPicker.exporter.suffix ?? "")]
        onAccepted: {
            DialogFolders.remember(exportPicker, "recordings")
            Recordings.exportWith(dialog.info.folder ?? "", dialog.info.serial ?? "", exportPicker.exporter.key ?? "",
                                  exportPicker.selectedFile)
            dialog.notified(qsTr("Exporting the recording as %1…").arg(exportPicker.exporter.title ?? ""), "share")
        }
    }

    Toast {
        id: notice

        property string task

        objectName: "recordingNotice"
        onActionTriggered: {
            const problem = DeviceManager.openTaskLogic(notice.task)
            if (problem !== "")
                dialog.notified(problem, "alert")
        }
    }

    Dialog {
        id: testPicker

        readonly property real bodyLimit: (parent ? parent.height : 0) - 2 * Theme.space.x4 - implicitHeaderHeight
                                          - implicitFooterHeight - topPadding - bottomPadding

        objectName: "recordingTestPicker"
        iconName: "check"
        tone: "lime"
        implicitWidth: Theme.size.smallDialog
        title: qsTr("Save as test")
        subtitle: qsTr("Pick the profile whose logic it checks")
        acceptText: ""
        rejectText: qsTr("Cancel")

        Flickable {
            id: testScroller

            width: testPicker.availableWidth
            height: implicitHeight
            implicitHeight: testPicker.bodyLimit > 0 ? Math.min(testList.implicitHeight, testPicker.bodyLimit)
                                                     : testList.implicitHeight
            contentWidth: width
            contentHeight: testList.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            clip: true

            T.ScrollBar.vertical: ScrollBar {}

            Column {
                id: testList

                objectName: "recordingTestProfiles"
                width: testScroller.width
                spacing: Theme.space.sm

                Repeater {
                    model: dialog.testProfiles

                    delegate: ProfileCard {}
                }

                Text {
                    objectName: "noTestProfiles"
                    width: parent.width
                    visible: dialog.testProfiles.length === 0
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    text: qsTr("No profile has logic yet — add logic to one with Edit logic… on the Profiles page.")
                    color: Theme.colors.textSecondary
                    font: Theme.type.text13.font
                }
            }
        }
    }

    component ProfileCard: T.AbstractButton {
        id: profileCard

        required property var modelData
        readonly property bool recorded: profileCard.modelData.id === (dialog.info.profileId ?? "")

        objectName: "recordingTestProfile"
        width: parent ? parent.width : implicitWidth
        implicitHeight: implicitContentHeight + topPadding + bottomPadding
        padding: Theme.space.md
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        Accessible.name: profileCard.modelData.name
        onClicked: dialog.saveTest(profileCard.modelData)

        background: Item {
            GlassPanel {
                anchors.fill: parent
                level: GlassPanel.Card
                radius: Theme.radius.lg
                hovered: profileCard.hovered
            }

            FocusRing {
                visible: profileCard.visualFocus
                baseRadius: Theme.radius.lg
            }
        }

        contentItem: Row {
            spacing: Theme.space.md

            Tile {
                anchors.verticalCenter: parent.verticalCenter
                small: true
                iconName: "layers"
                tone: "slate"
            }

            Column {
                anchors.verticalCenter: parent.verticalCenter
                width: Math.max(0, profileCard.availableWidth - Theme.size.tileSmall - Theme.space.md)

                Text {
                    objectName: "recordingTestProfileName"
                    width: parent.width
                    textFormat: Text.PlainText
                    text: profileCard.modelData.name
                    elide: Text.ElideRight
                    color: Theme.colors.textPrimary
                    font: Theme.type.label.font
                }

                Text {
                    width: parent.width
                    visible: profileCard.recorded
                    textFormat: Text.PlainText
                    text: qsTr("In use while recording")
                    elide: Text.ElideRight
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                }
            }
        }
    }
}
