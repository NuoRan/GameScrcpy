import QtQuick
import GameScrcpy.Theme

Item {
    id: capsule

    property string time
    property string note
    property string label: time

    implicitWidth: row.implicitWidth + 2 * Theme.size.statusPillPadding
    implicitHeight: Theme.size.statusPill

    Accessible.role: Accessible.StaticText
    Accessible.name: [capsule.label, capsule.note].filter(part => part !== "").join(" · ")

    Shadows {
        anchors.fill: parent
        radius: height / 2
        specs: Theme.glass.floatShadow
    }

    Frosted {
        anchors.fill: parent
        radius: height / 2
        blur: Theme.glass.statusBlur
        saturation: 1
    }

    Rectangle {
        objectName: "recordingFace"
        anchors.fill: parent
        radius: height / 2
        color: Theme.glass.statusPill
    }

    Row {
        id: row

        x: Theme.size.statusPillPadding
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.space.xs + Theme.space.xxs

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

        Text {
            objectName: "recordingTime"
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: capsule.time
            color: Theme.colors.textPrimary
            font: Theme.type.capBold.figures
        }

        Text {
            objectName: "recordingNote"
            anchors.verticalCenter: parent.verticalCenter
            visible: text !== ""
            textFormat: Text.PlainText
            text: capsule.note
            color: Theme.colors.textTertiary
            font: Theme.type.cap.font
        }
    }
}
