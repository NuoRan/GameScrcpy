pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Dialog {
    id: dialog

    property string taskId
    property string taskName
    property string openRun

    signal notify(string message, string tone)

    function show(id: string, name: string) {
        dialog.taskId = id
        dialog.taskName = name
        dialog.openRun = ""
        TaskRecords.runs.task = id
        dialog.open()
    }

    function clock(ms: real): string {
        const seconds = Math.max(0, Math.round(ms / 1000))
        const minutes = Math.floor(seconds / 60)
        return String(minutes).padStart(2, "0") + ":" + String(seconds % 60).padStart(2, "0")
    }

    function resultText(result: string): string {
        switch (result) {
        case "running":
            return qsTr("Running")
        case "done":
            return qsTr("Finished")
        case "failed":
            return qsTr("Failed")
        case "stopped":
            return qsTr("Stopped")
        case "missed":
            return qsTr("Missed")
        default:
            return result
        }
    }

    function resultInk(result: string): color {
        return result === "failed" ? Theme.colors.dangerText
             : result === "done" ? Theme.colors.successText : Theme.colors.textSecondary
    }

    objectName: "taskRunsDialog"
    implicitWidth: Theme.size.sheetWidth + Theme.space.x6l
    iconName: "history"
    tone: "teal"
    title: qsTr("Run records")
    subtitle: dialog.taskName
    acceptText: qsTr("Done")
    rejectText: ""
    alternativeText: TaskRecords.runs.count > 0 ? qsTr("Clear records") : ""
    onAlternativeChosen: {
        if (!TaskRecords.clearTask(dialog.taskId))
            dialog.notify(qsTr("Could not clear the records"), "bad")
    }

    ListView {
        id: runList

        objectName: "taskRunList"
        width: parent.width
        height: Math.min(contentHeight, Theme.size.runRecords)
        clip: true
        spacing: Theme.space.xs
        boundsBehavior: Flickable.StopAtBounds
        model: TaskRecords.runs

        T.ScrollBar.vertical: ScrollBar {}

        delegate: Column {
            id: run

            required property string runId
            required property string phone
            required property real startedMs
            required property real durationMs
            required property string result
            required property string message
            required property int stepCount
            readonly property bool expanded: dialog.openRun === run.runId

            objectName: "taskRunRow"
            width: ListView.view.width
            spacing: Theme.space.xs

            T.AbstractButton {
                id: head

                width: parent.width
                implicitHeight: Theme.size.componentRow
                hoverEnabled: true
                Accessible.name: [Qt.formatDateTime(new Date(run.startedMs), "yyyy-MM-dd HH:mm"), run.phone,
                                  dialog.resultText(run.result)].join(", ")
                onClicked: {
                    dialog.openRun = run.expanded ? "" : run.runId
                    if (!run.expanded)
                        return
                    TaskRecords.openRun(run.runId)
                }

                background: Rectangle {
                    radius: Theme.radius.md
                    color: run.expanded ? Theme.colors.stateSelected : head.hovered ? Theme.colors.stateHover : "transparent"
                }

                contentItem: RowLayout {
                    spacing: Theme.space.md

                    Icon {
                        Layout.leftMargin: Theme.space.sm
                        name: run.expanded ? "chevron-down" : "chevron-right"
                        size: Theme.size.iconSmall
                        color: Theme.colors.textTertiary
                    }

                    Text {
                        textFormat: Text.PlainText
                        text: Qt.formatDateTime(new Date(run.startedMs), "MM-dd HH:mm")
                        color: Theme.colors.textPrimary
                        font.pixelSize: Theme.type.label.size
                        font.features: ({ "tnum": 1 })
                    }

                    Text {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        text: [run.phone, qsTr("%n step(s)", "", run.stepCount), run.message].filter(part => part !== "").join(" · ")
                        elide: Text.ElideRight
                        color: Theme.colors.textTertiary
                        font.pixelSize: Theme.type.caption.size
                    }

                    Text {
                        textFormat: Text.PlainText
                        text: dialog.resultText(run.result)
                        color: dialog.resultInk(run.result)
                        font.pixelSize: Theme.type.caption.size
                        font.weight: Font.Medium
                    }

                    Text {
                        Layout.rightMargin: Theme.space.sm
                        textFormat: Text.PlainText
                        text: run.durationMs > 0 ? dialog.clock(run.durationMs) : "—"
                        color: Theme.colors.textTertiary
                        font.pixelSize: Theme.type.caption.size
                        font.features: ({ "tnum": 1 })
                    }
                }
            }

            Column {
                x: Theme.space.x3l
                width: parent.width - x
                visible: run.expanded
                spacing: Theme.space.xxs

                Repeater {
                    model: run.expanded ? TaskRecords.steps : null

                    delegate: RowLayout {
                        id: step

                        required property string name
                        required property real durationMs
                        required property string result
                        required property string message
                        required property string frame

                        objectName: "taskRunStep"
                        width: parent ? parent.width : 0
                        spacing: Theme.space.md

                        Rectangle {
                            implicitWidth: Theme.size.bpThumbWidth
                            implicitHeight: Theme.size.bpThumbHeight
                            radius: Theme.radius.xs
                            color: Theme.colors.videoBackdrop

                            Image {
                                anchors.fill: parent
                                visible: step.frame !== ""
                                source: step.frame !== "" ? "file:///" + step.frame : ""
                                asynchronous: true
                                fillMode: Image.PreserveAspectCrop
                                sourceSize.width: 2 * Theme.size.bpThumbWidth
                            }
                        }

                        Column {
                            Layout.fillWidth: true

                            Text {
                                width: parent.width
                                textFormat: Text.PlainText
                                text: step.name
                                elide: Text.ElideRight
                                color: step.result === "failed" ? Theme.colors.dangerText : Theme.colors.textPrimary
                                font.pixelSize: Theme.type.label.size
                            }

                            Text {
                                width: parent.width
                                visible: step.message !== ""
                                textFormat: Text.PlainText
                                text: step.message
                                wrapMode: Text.Wrap
                                color: Theme.colors.textTertiary
                                font.pixelSize: Theme.type.caption.size
                            }
                        }

                        Text {
                            textFormat: Text.PlainText
                            text: dialog.clock(step.durationMs)
                            color: Theme.colors.textTertiary
                            font.pixelSize: Theme.type.caption.size
                            font.features: ({ "tnum": 1 })
                        }
                    }
                }

                Button {
                    objectName: "openTaskStep"
                    small: true
                    tone: "ghost"
                    iconName: "workflow"
                    text: qsTr("Open this step in the logic")
                    onClicked: {
                        const problem = DeviceManager.openTaskStep(run.runId)
                        if (problem !== "")
                            dialog.notify(problem, "warn")
                    }
                }
            }
        }
    }

    Text {
        visible: TaskRecords.runs.count === 0
        textFormat: Text.PlainText
        text: qsTr("No runs yet")
        color: Theme.colors.textTertiary
        font.pixelSize: Theme.type.body.size
    }
}
