pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme

Rectangle {
    id: capsule

    property real framesPerSecond: -1
    property real latencyMs: -1
    property string transport
    property string profileName
    property string task
    property bool cameraLocked: false
    property string problem
    property bool flat: false
    property bool recording: false
    property string recordingText
    property string recordingNote
    readonly property bool hasContent: label.text !== "" || cameraLocked || problem !== "" || recording

    implicitWidth: content.implicitWidth
    implicitHeight: Theme.size.capsule
    visible: hasContent
    color: "transparent"

    Accessible.role: Accessible.StaticText
    Accessible.name: [problem, recording ? recordingText + " · " + recordingNote : "", cameraLocked ? lockText.text : "",
                      label.visible ? label.text : ""].filter(part => part !== "").join(" · ")

    component Pill: Rectangle {
        id: pill

        default property alias body: holder.data

        implicitWidth: holder.childrenRect.width + (capsule.flat ? 0 : 2 * Theme.space.md)
        implicitHeight: Theme.size.capsule
        radius: height / 2
        color: capsule.flat ? "transparent" : Theme.glass.thick

        SoftShadow {
            z: -1
            anchors.fill: parent
            visible: !capsule.flat
            radius: pill.radius
            color: Theme.glass.floatNear.color
            blur: Theme.glass.floatNear.blur
            spread: Theme.glass.floatNear.spread
            offset: Theme.glass.floatNear.offset
        }

        Item {
            id: holder

            x: capsule.flat ? 0 : Theme.space.md
            width: childrenRect.width
            height: parent.height
        }
    }

    Row {
        id: content

        anchors.verticalCenter: parent.verticalCenter
        spacing: capsule.flat ? Theme.space.md : Theme.space.xs

        Pill {
            visible: capsule.problem !== ""

            Row {
                objectName: "problemMark"
                anchors.verticalCenter: parent.verticalCenter
                visible: capsule.problem !== ""
                spacing: Theme.space.sm

                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.size.lockHalo
                    height: width
                    radius: width / 2
                    color: Theme.colors.warningSubtle

                    Rectangle {
                        anchors.centerIn: parent
                        width: Theme.size.lockMark
                        height: width
                        radius: width / 2
                        color: Theme.colors.warning
                    }
                }

                Text {
                    objectName: "problemText"
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: capsule.problem
                    color: Theme.colors.warningText
                    font.pixelSize: Theme.type.label.size
                    font.weight: Font.DemiBold
                }
            }
        }

        Pill {
            visible: capsule.recording

            Row {
                objectName: "recordingMark"
                anchors.verticalCenter: parent.verticalCenter
                visible: capsule.recording
                spacing: Theme.space.sm

                Rectangle {
                    objectName: "recordingDot"
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.size.lockHalo
                    height: width
                    radius: width / 2
                    color: Theme.colors.dangerSubtle

                    Rectangle {
                        anchors.centerIn: parent
                        width: Theme.size.lockMark
                        height: width
                        radius: width / 2
                        color: Theme.colors.danger
                    }
                }

                Text {
                    objectName: "recordingTime"
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: capsule.recordingText
                    color: Theme.colors.textPrimary
                    font.pixelSize: Theme.type.label.size
                    font.weight: Font.DemiBold
                    font.features: ({ "tnum": 1 })
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: capsule.recordingNote !== ""
                    textFormat: Text.PlainText
                    text: "/"
                    color: Theme.colors.textTertiary
                    font.pixelSize: Theme.type.label.size
                }

                Text {
                    objectName: "recordingNote"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: text !== ""
                    textFormat: Text.PlainText
                    text: capsule.recordingNote
                    color: Theme.colors.textSecondary
                    font.pixelSize: Theme.type.label.size
                    font.weight: Theme.type.label.weight
                }
            }
        }

        Pill {
            visible: capsule.cameraLocked

            Row {
                id: lockMark

                objectName: "lockMark"
                anchors.verticalCenter: parent.verticalCenter
                visible: capsule.cameraLocked
                spacing: Theme.space.sm

                Rectangle {
                    objectName: "lockDot"
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.size.lockHalo
                    height: width
                    radius: width / 2
                    color: Theme.colors.accentRing

                    Rectangle {
                        anchors.centerIn: parent
                        width: Theme.size.lockMark
                        height: width
                        radius: width / 2
                        color: Theme.colors.accent
                    }
                }

                Text {
                    id: lockText

                    objectName: "lockText"
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: qsTr("Camera locked")
                    color: Theme.colors.textPrimary
                    font.pixelSize: Theme.type.label.size
                    font.weight: Font.DemiBold
                }
            }
        }

        Pill {
            visible: label.text !== "" && !capsule.recording

            Text {
                id: label

                objectName: "text"
                anchors.verticalCenter: parent.verticalCenter
                visible: text !== "" && !capsule.recording
                textFormat: Text.PlainText
                text: {
                    const parts = []
                    if (capsule.task !== "")
                        parts.push(capsule.task)
                    if (capsule.profileName !== "")
                        parts.push(capsule.profileName)
                    if (capsule.framesPerSecond >= 0)
                        parts.push(qsTr("%1 fps").arg(Math.round(capsule.framesPerSecond)))
                    if (capsule.latencyMs >= 0)
                        parts.push(qsTr("%1 ms").arg(Math.round(capsule.latencyMs)))
                    if (capsule.transport !== "")
                        parts.push(capsule.transport)
                    return parts.join(" · ")
                }
                color: Theme.colors.textPrimary
                font.pixelSize: Theme.type.label.size
                font.weight: Theme.type.label.weight
                font.features: ({ "tnum": 1 })
            }
        }
    }
}
