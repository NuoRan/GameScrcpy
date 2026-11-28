pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Item {
    id: detail

    property bool runOpen: false
    property string runId
    property int stepCount: 0
    property string shownFrame: ""
    property var clock

    signal frameChosen(string frame)
    signal notify(string message, string tone)

    readonly property bool pictured: detail.runOpen && TaskRecords.steps.leadFrame !== ""

    width: parent ? parent.width : 0
    height: Math.max(detail.pictured ? bigFrame.height : 0, stepColumn.implicitHeight) + Theme.space.sm
    visible: detail.runOpen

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
            visible: detail.shownFrame !== ""
            source: detail.shownFrame !== "" ? "file:///" + detail.shownFrame : ""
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
            visible: detail.runOpen && TaskRecords.steps.count === 0
            textFormat: Text.PlainText
            text: qsTr("No steps were recorded in this run")
            wrapMode: Text.Wrap
            color: Theme.colors.textTertiary
            font: Theme.type.small.font
        }

        Repeater {
            model: detail.runOpen ? TaskRecords.steps : null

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
                    onTapped: detail.frameChosen(step.frame)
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
                    text: detail.clock(step.durationMs)
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.figures
                }
            }
        }

        Item {
            width: parent.width
            height: openStep.height + Theme.space.sm
            visible: detail.stepCount > 0

            Button {
                id: openStep

                objectName: "openTaskStep"
                anchors.right: parent.right
                y: Theme.space.sm
                small: true
                iconName: "workflow"
                text: qsTr("Open this step in the logic")
                onClicked: {
                    const problem = DeviceManager.openTaskStep(detail.runId)
                    if (problem !== "")
                        detail.notify(problem, "warn")
                }
            }
        }
    }
}
