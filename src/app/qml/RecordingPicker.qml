pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Dialog {
    id: picker

    property var recordings: null
    property string logicName
    property bool recordable: false
    property string chosen
    readonly property var entries: picker.recordings !== null ? picker.recordings.entries : []

    signal recordingChosen(url file)
    signal recordWanted()

    function ask() {
        if (picker.recordings !== null)
            picker.recordings.refresh()
        picker.chosen = ""
        picker.pickNewest()
        picker.open()
    }

    function pickNewest() {
        if (picker.entries.some(entry => entry.folder === picker.chosen && entry.broken !== true))
            return
        const usable = picker.entries.find(entry => entry.broken !== true)
        picker.chosen = usable !== undefined ? usable.folder : ""
    }

    onEntriesChanged: picker.pickNewest()

    objectName: "recordingPicker"
    iconName: "flask"
    tone: "teal"
    implicitWidth: Theme.size.mcpConfirmDialog
    title: picker.logicName !== "" ? qsTr("Run “%1” on a recording").arg(picker.logicName) : qsTr("Run on a recording")
    subtitle: picker.recordings === null ? ""
            : [picker.recordings.phone, qsTr("%n recording(s)", "", picker.entries.length)]
                .filter(part => part !== "").join(" · ")
    alternativeText: picker.recordable ? qsTr("Record a run") : ""
    alternativeIcon: "record"
    onAlternativeChosen: picker.recordWanted()
    acceptText: qsTr("Run")
    acceptIcon: "play"
    acceptEnabled: picker.chosen !== ""
    onAccepted: {
        const entry = picker.entries.find(each => each.folder === picker.chosen)
        if (entry !== undefined)
            picker.recordingChosen(entry.url)
    }

    Column {
        width: parent.width
        spacing: Theme.space.sm

        Text {
            objectName: "recordingPickerEmpty"
            width: parent.width
            visible: picker.entries.length === 0
            textFormat: Text.PlainText
            text: picker.recordings !== null && picker.recordings.loading ? qsTr("Looking for recordings…")
                                                                         : qsTr("This phone has no recordings yet.")
            color: Theme.colors.textSecondary
            font: Theme.type.body.font
            wrapMode: Text.Wrap
        }

        Repeater {
            model: picker.entries

            delegate: ChoiceCard {
                id: choice

                required property var modelData
                readonly property string thumbnail: choice.modelData.thumbnail ?? ""
                readonly property bool broken: choice.modelData.broken === true

                objectName: "recordingChoice"
                width: parent.width
                padding: Theme.space.sm + Theme.space.xxs
                enabled: !choice.broken
                selected: choice.modelData.folder === picker.chosen
                text: choice.modelData.when ?? ""
                detail: choice.broken ? (choice.modelData.reason ?? "")
                                      : [choice.modelData.duration ?? "",
                                         qsTr("%n operation(s)", "", choice.modelData.operations ?? 0)]
                                        .filter(part => part !== "").join(" · ")
                onClicked: picker.chosen = choice.modelData.folder
                onDoubleClicked: {
                    picker.chosen = choice.modelData.folder
                    picker.confirm()
                }
                leading: Rectangle {
                    width: Theme.size.recordingThumbWidth
                    height: Theme.size.recordingThumbHeight
                    radius: Theme.radius.sm
                    color: Theme.colors.videoBackdrop
                    clip: true

                    ThumbnailView {
                        anchors.fill: parent
                        visible: choice.thumbnail !== ""
                        radius: Theme.radius.sm
                        source: choice.thumbnail
                    }

                    Icon {
                        anchors.centerIn: parent
                        visible: choice.thumbnail === ""
                        name: choice.broken ? "alert" : "monplay"
                        color: choice.broken ? Theme.colors.warningText : Theme.glass.onPictureText
                    }
                }
            }
        }
    }
}
