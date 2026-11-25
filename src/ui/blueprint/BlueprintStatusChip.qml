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
    readonly property bool checking: status === "checking"
    readonly property color tone: checking ? Theme.colors.accentText
                                         : failed ? Theme.colors.dangerText
                                                  : warned ? Theme.colors.warningText : Theme.colors.successText
    readonly property string summary: {
        if (checking)
            return qsTr("Checking…")
        const errors = qsTr("%n error(s)", "", errorCount)
        const warnings = qsTr("%n warning(s)", "", warningCount)
        if (failed)
            return warningCount > 0 ? qsTr("%1 · %2").arg(errors).arg(warnings) : errors
        return warned ? warnings : qsTr("Compiled")
    }

    objectName: "bpStatusChip"
    implicitWidth: leftPadding + implicitContentWidth + rightPadding
    implicitHeight: Theme.size.controlSmall
    leftPadding: Theme.space.sm
    rightPadding: Theme.space.sm
    hoverEnabled: true
    focusPolicy: Qt.TabFocus

    Accessible.role: Accessible.Button
    Accessible.name: summary
    Accessible.description: qsTr("Compile results")

    background: Rectangle {
        radius: Theme.radius.md
        color: chip.failed ? Theme.colors.dangerSubtle
                            : chip.warned ? Theme.colors.warningSubtle
                                          : chip.checking ? Theme.colors.accentSubtle : "transparent"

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
        spacing: Theme.space.xs

        Icon {
            anchors.verticalCenter: parent.verticalCenter
            name: chip.failed ? "circle-x"
                                     : chip.warned ? "triangle-alert"
                                                   : chip.checking ? "refresh-cw" : "circle-check"
            size: Theme.size.iconSmall
            color: chip.tone
        }

        Text {
            objectName: "bpChipText"
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: chip.summary
            color: chip.failed || chip.warned || chip.checking ? chip.tone : Theme.colors.textSecondary
            font.pixelSize: Theme.type.caption.size
            font.weight: Font.Medium
        }
    }

    Tooltip {
        text: qsTr("Compile results")
        wanted: chip.hovered && !chip.down
    }
}
