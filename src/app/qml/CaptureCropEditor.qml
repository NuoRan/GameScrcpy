pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls

Item {
    id: editor

    property rect picture
    property rect box: Qt.rect(0, 0, 1, 1)
    property alias area: frame.area

    signal applied(rect area)
    signal cancelled()
    signal automatic()

    onBoxChanged: area = box
    onVisibleChanged: {
        if (visible) {
            area = box
            forceActiveFocus()
        }
    }

    Keys.onEscapePressed: editor.cancelled()

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        hoverEnabled: true
        onWheel: wheel => wheel.accepted = true
    }

    CropFrame {
        id: frame

        anchors.fill: parent
        picture: editor.picture
    }

    Item {
        id: bar

        objectName: "cropBar"
        anchors.horizontalCenter: parent.horizontalCenter
        y: Math.max(editor.picture.y + Theme.space.md,
                    editor.picture.y + editor.picture.height - height - Theme.space.lg)
        width: row.implicitWidth + 2 * Theme.space.md
        height: row.implicitHeight + 2 * Theme.space.sm

        GlassPanel {
            anchors.fill: parent
            level: GlassPanel.Thick
            radius: Theme.radius.lg
        }

        Row {
            id: row

            anchors.centerIn: parent
            spacing: Theme.space.sm

            Button {
                objectName: "cropAutomatic"
                small: true
                tone: "ghost"
                iconName: "reset"
                text: qsTr("Restore the whole picture")
                onClicked: editor.automatic()
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                rightPadding: Theme.space.sm
                textFormat: Text.PlainText
                text: qsTr("Drag the box onto the phone screen")
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }

            Button {
                objectName: "cropCancel"
                small: true
                text: qsTr("Cancel")
                onClicked: editor.cancelled()
            }

            Button {
                objectName: "cropApply"
                small: true
                tone: "primary"
                text: qsTr("Done")
                onClicked: editor.applied(editor.area)
            }
        }
    }
}
