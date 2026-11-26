pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Icons

Item {
    id: capsule

    property real framesPerSecond: -1
    property real latencyMs: -1
    property string transport
    property string transportIcon: transport.toLowerCase().indexOf("usb") >= 0 ? "usb" : "wifi"
    property string profileName
    property string task
    property bool cameraLocked: false
    property string problem
    property bool flat: false
    property bool recording: false
    property string recordingText
    property string recordingNote

    readonly property string rateText: {
        const parts = []
        if (capsule.framesPerSecond >= 0)
            parts.push(qsTr("%1 fps").arg(Math.round(capsule.framesPerSecond)))
        if (capsule.latencyMs >= 0)
            parts.push(qsTr("%1 ms").arg(Math.round(capsule.latencyMs)))
        return parts.join(" · ")
    }
    readonly property string profileText: [capsule.task, capsule.profileName].filter(part => part !== "").join(" · ")
    readonly property string summary: [capsule.profileText, capsule.rateText, capsule.transport]
                                      .filter(part => part !== "").join(" · ")
    readonly property bool hasContent: summary !== "" || cameraLocked || problem !== "" || recording

    implicitWidth: content.implicitWidth
    implicitHeight: Theme.size.statusPill
    visible: hasContent

    Accessible.role: Accessible.StaticText
    Accessible.name: [problem, recording ? recordingText + " · " + recordingNote : "", cameraLocked ? lockText.text : "",
                      recording ? "" : summary].filter(part => part !== "").join(" · ")

    component Pill: Item {
        id: pill

        default property alias body: holder.data

        implicitWidth: holder.implicitWidth + (capsule.flat ? 0 : 2 * Theme.size.statusPillPadding)
        implicitHeight: Theme.size.statusPill

        Shadows {
            anchors.fill: parent
            visible: !capsule.flat
            radius: height / 2
            specs: Theme.glass.floatShadow
        }

        Frosted {
            anchors.fill: parent
            visible: !capsule.flat
            radius: height / 2
            blur: Theme.glass.statusBlur
            saturation: 1
        }

        Rectangle {
            objectName: "pillFace"
            anchors.fill: parent
            visible: !capsule.flat
            radius: height / 2
            color: Theme.glass.statusPill
        }

        Row {
            id: holder

            x: capsule.flat ? 0 : Theme.size.statusPillPadding
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.xs + Theme.space.xxs
        }
    }

    component PillIcon: Icon {
        anchors.verticalCenter: parent.verticalCenter
        size: Theme.size.iconStatus
        color: Theme.colors.textSecondary
    }

    component PillText: Text {
        anchors.verticalCenter: parent.verticalCenter
        textFormat: Text.PlainText
        color: Theme.colors.textPrimary
        font: Theme.type.capMedium.figures
    }

    Row {
        id: content

        anchors.verticalCenter: parent.verticalCenter
        spacing: capsule.flat ? Theme.space.md : Theme.space.xs + Theme.space.xxs

        Pill {
            objectName: "problemMark"
            visible: capsule.problem !== ""

            PillIcon {
                name: "alert"
                color: Theme.colors.warningText
            }

            PillText {
                objectName: "problemText"
                text: capsule.problem
                color: Theme.colors.warningText
            }
        }

        Pill {
            objectName: "recordingMark"
            visible: capsule.recording

            Rectangle {
                objectName: "recordingDot"
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.size.recordingDot
                height: width
                radius: width / 2
                color: Theme.colors.danger

                Rectangle {
                    anchors.centerIn: parent
                    z: -1
                    width: parent.width + 2 * Theme.size.pillHalo
                    height: width
                    radius: width / 2
                    color: Theme.glass.recordingHalo
                }
            }

            PillText {
                objectName: "recordingTime"
                text: capsule.recordingText
                font: Theme.type.capBold.figures
            }

            PillText {
                objectName: "recordingNote"
                visible: text !== ""
                text: capsule.recordingNote
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }
        }

        Pill {
            objectName: "lockMark"
            visible: capsule.cameraLocked

            PillIcon {
                objectName: "lockDot"
                name: "lock"
                color: Theme.colors.accentText
            }

            PillText {
                id: lockText

                objectName: "lockText"
                text: qsTr("Camera locked")
            }
        }

        Pill {
            objectName: "profilePill"
            visible: capsule.profileText !== "" && !capsule.recording

            PillIcon {
                name: "layers"
            }

            PillText {
                objectName: "profileText"
                text: capsule.profileText
            }
        }

        Pill {
            objectName: "ratePill"
            visible: capsule.rateText !== "" && !capsule.recording

            PillIcon {
                name: "gauge"
            }

            PillText {
                objectName: "rateText"
                text: capsule.rateText
            }
        }

        Pill {
            objectName: "transportPill"
            visible: capsule.transport !== "" && !capsule.recording

            PillIcon {
                name: capsule.transportIcon
            }

            PillText {
                objectName: "transportText"
                text: capsule.transport
            }
        }
    }
}
