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

                Item {
                    id: detail

                    readonly property bool pictured: run.expanded && TaskRecords.steps.leadFrame !== ""

                    width: parent.width
                    height: Math.max(detail.pictured ? bigFrame.height : 0, stepColumn.implicitHeight) + Theme.space.sm
                    visible: run.expanded

                    Rectangle {
                        id: bigFrame

                        objectName: "taskRunFrame"
                        visible: detail.pictured
                        x: Theme.space.sm
                        width: Theme.size.runFrameWidth
                        height: Theme.size.runFrameHeight
                        radius: Theme.radius.thumb
                        color: Theme.colors.videoBackdrop
                        clip: true

                        Image {
                            anchors.fill: parent
                            visible: dialog.shownFrame !== ""
                            source: dialog.shownFrame !== "" ? "file:///" + dialog.shownFrame : ""
                            asynchronous: true
                            fillMode: Image.PreserveAspectCrop
                        }
                    }

                    Column {
                        id: stepColumn

                        objectName: "taskRunSteps"
                        anchors.left: detail.pictured ? bigFrame.right : parent.left
                        anchors.leftMargin: detail.pictured ? Theme.space.md : Theme.space.sm
                        anchors.right: parent.right
                        spacing: Theme.space.xs

                        Text {
                            objectName: "taskRunNoSteps"
                            width: parent.width
                            visible: run.expanded && TaskRecords.steps.count === 0
                            textFormat: Text.PlainText
                            text: qsTr("No steps were recorded in this run")
                            wrapMode: Text.Wrap
                            color: Theme.colors.textTertiary
                            font: Theme.type.small.font
                        }

                        Repeater {
                            model: run.expanded ? TaskRecords.steps : null

                            delegate: Rectangle {
                                id: step

                                required property string name
                                required property real durationMs
                                required property string result
                                required property string message
                                required property string frame

                                readonly property bool failed: step.result === "failed"

                                objectName: "taskRunStep"
                                width: parent ? parent.width : 0
                                height: Math.max(Theme.size.stepThumbHeight, stepText.implicitHeight) + 2 * Theme.space.xs
                                radius: Theme.radius.md
                                color: step.failed ? Theme.colors.dangerSubtle
                                     : stepHover.hovered ? Theme.colors.stateHover : "transparent"

                                HoverHandler {
                                    id: stepHover
                                }

                                TapHandler {
                                    enabled: step.frame !== ""
                                    onTapped: dialog.shownFrame = step.frame
                                }

                                Rectangle {
                                    id: stepThumb

                                    objectName: "taskRunStepThumb"
                                    visible: detail.pictured
                                    x: Theme.space.sm - Theme.space.xxs
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: detail.pictured ? Theme.size.stepThumbWidth : 0
                                    height: Theme.size.stepThumbHeight
                                    radius: Theme.radius.frame
                                    color: step.frame !== "" ? Theme.colors.videoBackdrop : Theme.colors.bgSunken
                                    border.width: step.frame !== "" ? 0 : Theme.size.stroke
                                    border.color: Theme.colors.strokeSubtle
                                    clip: true

                                    Image {
                                        anchors.fill: parent
                                        visible: step.frame !== ""
                                        source: step.frame !== "" ? "file:///" + step.frame : ""
                                        asynchronous: true
                                        fillMode: Image.PreserveAspectCrop
                                        sourceSize.width: 2 * Theme.size.stepThumbWidth
                                    }
                                }

                                Icon {
                                    id: stepMark

                                    anchors.left: stepThumb.right
                                    anchors.leftMargin: detail.pictured ? Theme.space.sm : 0
                                    anchors.verticalCenter: parent.verticalCenter
                                    name: step.failed ? "xc" : "okc"
                                    color: step.failed ? Theme.colors.dangerText : Theme.colors.successText
                                }

                                Column {
                                    id: stepText

                                    anchors.left: stepMark.right
                                    anchors.leftMargin: Theme.space.sm
                                    anchors.right: stepTime.left
                                    anchors.rightMargin: Theme.space.sm
                                    anchors.verticalCenter: parent.verticalCenter

                                    Text {
                                        width: parent.width
                                        textFormat: Text.PlainText
                                        text: step.message !== "" && step.failed ? qsTr("%1: %2").arg(step.name).arg(step.message) : step.name
                                        wrapMode: Text.Wrap
                                        color: Theme.colors.textPrimary
                                        font: Theme.type.small.font
                                    }

                                    Text {
                                        width: parent.width
                                        visible: step.message !== "" && !step.failed
                                        textFormat: Text.PlainText
                                        text: step.message
                                        wrapMode: Text.Wrap
                                        color: Theme.colors.textTertiary
                                        font: Theme.type.cap.font
                                    }
                                }

                                Text {
                                    id: stepTime

                                    anchors.right: parent.right
                                    anchors.rightMargin: Theme.space.sm
                                    anchors.verticalCenter: parent.verticalCenter
                                    textFormat: Text.PlainText
                                    text: dialog.clock(step.durationMs)
                                    color: Theme.colors.textTertiary
                                    font: Theme.type.cap.figures
                                }
                            }
                        }

                        Item {
                            width: parent.width
                            height: openStep.height + Theme.space.sm
                            visible: run.stepCount > 0

                            Button {
                                id: openStep

                                objectName: "openTaskStep"
                                anchors.right: parent.right
                                y: Theme.space.sm
                                small: true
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
