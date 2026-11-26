import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons

T.AbstractButton {
    id: control

    property int count: -1
    property string iconName
    property bool selected: false
    property color dot: "transparent"

    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: Theme.size.chipLarge
    leftPadding: Theme.size.chipPaddingLarge
    rightPadding: Theme.size.chipPaddingLarge
    spacing: Theme.size.chipGap
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    opacity: enabled ? 1 : Theme.disabledOpacity

    Accessible.role: Accessible.RadioButton
    Accessible.name: count >= 0 ? text + " " + count : text
    Accessible.selectable: true
    Accessible.checked: checked
    Accessible.selected: selected
    checked: selected

    contentItem: Row {
        spacing: control.spacing

        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            visible: control.dot.a > 0
            width: Theme.size.bpMemberMark
            height: width
            radius: width / 2
            color: control.dot
        }

        Icon {
            anchors.verticalCenter: parent.verticalCenter
            visible: control.iconName !== ""
            name: control.iconName
            size: Theme.size.iconTiny
            color: control.selected ? Theme.colors.textPrimary : Theme.colors.textSecondary
        }

        Text {
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: control.text
            color: control.selected ? Theme.colors.textPrimary : Theme.colors.textSecondary
            font: Theme.type.smallMedium.font
        }

        Text {
            objectName: "count"
            anchors.verticalCenter: parent.verticalCenter
            visible: control.count >= 0
            textFormat: Text.PlainText
            text: control.count
            color: Theme.colors.textTertiary
            font: Theme.type.smallMedium.figures
        }
    }

    background: Item {
        Shadows {
            anchors.fill: parent
            visible: control.selected
            radius: face.radius
            specs: Theme.glass.controlShadow
        }

        Rectangle {
            anchors.fill: parent
            anchors.margins: control.selected && !Theme.dark ? -Theme.size.stroke : 0
            radius: height / 2
            color: "transparent"
            visible: !control.selected || !Theme.dark
            border.width: Theme.size.stroke
            border.color: control.selected ? Theme.glass.lightEdge : Theme.colors.strokeDefault
        }

        Rectangle {
            id: face

            objectName: "face"
            anchors.fill: parent
            radius: height / 2
            color: control.selected ? Theme.glass.thumb : "transparent"

            StateLayer {
                anchors.fill: parent
                radius: face.radius
                visible: !control.selected
                hovered: control.hovered
                pressed: control.down
            }
        }

        FocusRing {
            visible: control.visualFocus
            baseRadius: face.radius
        }
    }
}
