pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons

T.AbstractButton {
    id: control

    property string iconName
    property string iconPath
    property string tone: "slate"
    property bool smallTile: false
    property string detail
    property bool monoDetail: false
    property bool selected: false
    property bool radio: true
    property Component leading: null
    default property alias trailing: trailingRow.data
    readonly property bool hasIcon: control.iconName !== "" || control.iconPath !== ""

    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: Math.max(lead.height, texts.implicitHeight, trailingRow.implicitHeight) + topPadding + bottomPadding
    padding: Theme.space.md
    spacing: Theme.space.md
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    checked: control.selected
    opacity: enabled ? 1 : Theme.disabledOpacity

    Accessible.role: control.radio ? Accessible.RadioButton : Accessible.Button
    Accessible.name: control.text
    Accessible.description: control.detail
    Accessible.checkable: control.radio
    Accessible.checked: control.selected
    Keys.onReturnPressed: control.clicked()
    Keys.onEnterPressed: control.clicked()

    background: Item {
        Shadows {
            anchors.fill: parent
            radius: Theme.radius.lg
            specs: control.hovered ? Theme.glass.cardHoverShadow : Theme.glass.cardShadow
        }

        Rectangle {
            anchors.fill: parent
            radius: Theme.radius.lg
            color: control.hovered ? Theme.glass.cardHover : Theme.glass.card
        }

        Rectangle {
            anchors.fill: parent
            anchors.margins: -Theme.size.selectRing
            visible: control.selected
            radius: Theme.radius.lg + Theme.size.selectRing
            color: "transparent"
            border.width: Theme.size.selectRing
            border.color: Theme.colors.accent
        }

        FocusRing {
            visible: control.visualFocus
            baseRadius: Theme.radius.lg
        }
    }

    contentItem: Item {
        implicitWidth: lead.width + texts.implicitWidth + trailingRow.implicitWidth + 2 * control.spacing

        Item {
            id: lead

            anchors.verticalCenter: parent.verticalCenter
            width: leadLoader.active ? leadLoader.width : control.hasIcon ? tile.width : 0
            height: leadLoader.active ? leadLoader.height : control.hasIcon ? tile.height : 0

            Tile {
                id: tile

                visible: !leadLoader.active && control.hasIcon
                small: control.smallTile
                iconName: control.iconName
                iconPath: control.iconPath
                tone: control.tone
            }

            Loader {
                id: leadLoader

                active: control.leading !== null
                sourceComponent: control.leading
            }
        }

        Column {
            id: texts

            anchors.left: lead.right
            anchors.leftMargin: lead.width > 0 ? control.spacing : 0
            anchors.right: trailingRow.left
            anchors.rightMargin: control.spacing
            anchors.verticalCenter: parent.verticalCenter

            Text {
                width: parent.width
                textFormat: Text.PlainText
                text: control.text
                elide: Text.ElideRight
                color: Theme.colors.textPrimary
                font: Theme.type.label.figures
            }

            Text {
                width: parent.width
                visible: control.detail !== ""
                textFormat: Text.PlainText
                text: control.detail
                elide: Text.ElideRight
                color: Theme.colors.textTertiary
                font: control.monoDetail ? Theme.type.monoSmall.font : Theme.type.cap.figures
            }
        }

        Row {
            id: trailingRow

            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.sm

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                visible: control.radio
                width: Theme.size.check
                height: Theme.size.check
                radius: width / 2
                color: "transparent"
                border.width: control.selected ? Theme.size.radioDot : Theme.size.strokeBold
                border.color: control.selected ? Theme.colors.accent : Theme.colors.strokeStrong
            }
        }
    }
}
