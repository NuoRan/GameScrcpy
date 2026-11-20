pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons

T.AbstractButton {
    id: chip

    property string status: "ok"
    property int errorCount: 0
    property int warningCount: 0

    readonly property bool failed: status === "errors"
    readonly property bool warned: status === "warnings"
    readonly property color mark: failed ? Theme.colors.dangerText
                                : warned ? Theme.colors.warningText : Theme.colors.successText
    readonly property color fill: failed ? Theme.colors.dangerSubtle
                                : warned ? Theme.colors.warningSubtle : Theme.colors.successSubtle
    readonly property string iconName: failed ? "circle-x" : warned ? "triangle-alert" : "circle-check"

    objectName: "bpCompileChip"
    leftPadding: Theme.space.sm + Theme.space.xxs
    rightPadding: Theme.space.sm + Theme.space.xxs
    implicitHeight: Theme.size.chip
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    Accessible.role: Accessible.Button
    Accessible.name: caption.text
    Accessible.description: qsTr("Show the compile results")

    contentItem: Row {
        id: label

        spacing: Theme.space.xs

        Icon {
            anchors.verticalCenter: parent.verticalCenter
            name: chip.iconName
            size: Theme.size.iconSmall
            color: chip.mark
        }

        Text {
            id: caption

            objectName: "bpChipText"
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: chip.failed ? qsTr("%n error(s)", "", Math.max(1, chip.errorCount))
                 : chip.warned ? qsTr("%n warning(s)", "", Math.max(1, chip.warningCount))
                 : qsTr("Compiled")
            color: chip.mark
            font.pixelSize: Theme.type.caption.size
            font.weight: Font.Medium
        }
    }

    background: Rectangle {
        radius: height / 2
        color: chip.hovered ? Theme.colors.stateHover : chip.fill
        border.width: chip.activeFocus ? Theme.size.focusRing : 0
        border.color: Theme.colors.accentEdge
    }
}
