import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls

T.AbstractButton {
    id: chip

    property string status: "ok"
    property int errorCount: 0
    property int warningCount: 0

    readonly property bool failed: status === "errors"
    readonly property bool warned: status === "warnings"
    readonly property color tone: failed ? Theme.colors.dangerText
                                         : warned ? Theme.colors.warningText : Theme.colors.successText
    readonly property string summary: {
        const errors = qsTr("%n error(s)", "", errorCount)
        const warnings = qsTr("%n warning(s)", "", warningCount)
        if (failed)
            return warningCount > 0 ? qsTr("%1 · %2").arg(errors).arg(warnings) : errors
        return warned ? warnings : qsTr("Compiled")
    }

    objectName: "bpStatusChip"
    implicitWidth: leftPadding + implicitContentWidth + rightPadding
    implicitHeight: Theme.size.chip
    leftPadding: Theme.size.chipPadding
    rightPadding: Theme.size.chipPadding
    hoverEnabled: true
    focusPolicy: Qt.TabFocus

    Accessible.role: Accessible.Button
    Accessible.name: summary
    Accessible.description: qsTr("Compile results")

    background: Rectangle {
        radius: height / 2
        color: chip.failed ? Theme.colors.dangerSubtle : chip.warned ? Theme.colors.warningSubtle : Theme.colors.successSubtle

        StateLayer {
            anchors.fill: parent
            radius: parent.radius
            hovered: chip.hovered
            pressed: chip.down
        }

        FocusRing {
            visible: chip.visualFocus
            baseRadius: parent.radius
        }
    }

    contentItem: Row {
        spacing: Theme.size.chipGap

        Icon {
            anchors.verticalCenter: parent.verticalCenter
            name: chip.failed ? "xc" : chip.warned ? "alert" : "okc"
            size: Theme.size.iconTiny
            color: chip.tone
        }

        Text {
            objectName: "bpChipText"
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: chip.summary
            color: chip.tone
            font: Theme.type.tinyMedium.font
        }
    }

    Tooltip {
        text: qsTr("Compile results")
        wanted: chip.hovered && !chip.down
    }
}
