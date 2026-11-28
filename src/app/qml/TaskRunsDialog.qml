pragma ComponentBehavior: Bound

import QtQuick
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
    property string shownFrame

    signal notify(string message, string tone)

    function show(id: string, name: string) {
        dialog.taskId = id
        dialog.taskName = name
        dialog.openRun = ""
        dialog.shownFrame = ""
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

    function resultTone(result: string): string {
        return result === "failed" ? "bad" : result === "done" ? "ok" : result === "running" ? "live" : "off"
    }

    objectName: "taskRunsDialog"
    implicitWidth: Theme.size.taskRunsDialog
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
    onClosed: {
        dialog.openRun = ""
        dialog.shownFrame = ""
        TaskRecords.closeRun()
    }

    Column {
        width: parent.width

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
                spacing: Theme.space.sm

                T.AbstractButton {
                    id: head

                    objectName: "taskRunHead"
                    width: parent.width
                    implicitHeight: Theme.size.settingCompact
                    hoverEnabled: true
                    Accessible.name: [Qt.formatDateTime(new Date(run.startedMs), "yyyy-MM-dd HH:mm"), run.phone,
                                      dialog.resultText(run.result)].join(", ")
                    onClicked: {
                        const opening = !run.expanded
                        dialog.openRun = ""
                        if (opening)
                            TaskRecords.openRun(run.runId)
                        else
                            TaskRecords.closeRun()
                        dialog.shownFrame = opening ? TaskRecords.steps.leadFrame : ""
                        dialog.openRun = opening ? run.runId : ""
                    }

                    background: Rectangle {
                        radius: Theme.radius.md
                        color: run.expanded ? Theme.colors.stateSelected : head.hovered ? Theme.colors.stateHover : "transparent"
                    }

                    contentItem: Item {
                        Icon {
                            id: headChevron

                            x: Theme.space.sm
                            anchors.verticalCenter: parent.verticalCenter
                            name: run.expanded ? "cd" : "cr"
                            color: Theme.colors.textTertiary
                        }

                        Column {
                            anchors.left: headChevron.right
                            anchors.leftMargin: Theme.space.sm
                            anchors.right: headPill.left
                            anchors.rightMargin: Theme.space.md
                            anchors.verticalCenter: parent.verticalCenter

                            Text {
                                width: parent.width
                                textFormat: Text.PlainText
                                text: qsTr("%1 · %2").arg(dialog.taskName).arg(Qt.formatDateTime(new Date(run.startedMs), "MM-dd HH:mm"))
                                elide: Text.ElideRight
                                color: Theme.colors.textPrimary
                                font: Theme.type.label.font
                            }

                            Text {
                                width: parent.width
                                textFormat: Text.PlainText
                                text: [run.phone, run.durationMs > 0 ? qsTr("took %1").arg(dialog.clock(run.durationMs)) : "",
                                       qsTr("%n step(s)", "", run.stepCount), run.message].filter(part => part !== "").join(" · ")
                                elide: Text.ElideRight
                                color: Theme.colors.textTertiary
                                font: Theme.type.cap.font
                            }
                        }

                        StatusPill {
                            id: headPill

                            anchors.right: parent.right
                            anchors.rightMargin: Theme.space.sm
                            anchors.verticalCenter: parent.verticalCenter
                            tone: dialog.resultTone(run.result)
                            text: dialog.resultText(run.result)
                        }
                    }
                }

                TaskRunDetail {
                    runOpen: run.expanded
                    runId: run.runId
                    stepCount: run.stepCount
                    shownFrame: dialog.shownFrame
                    clock: ms => dialog.clock(ms)
                    onFrameChosen: frame => dialog.shownFrame = frame
                    onNotify: (message, tone) => dialog.notify(message, tone)
                }
            }
        }

        Text {
            visible: TaskRecords.runs.count === 0
            textFormat: Text.PlainText
            text: qsTr("No runs yet")
            color: Theme.colors.textTertiary
            font: Theme.type.body.font
        }
    }
}
