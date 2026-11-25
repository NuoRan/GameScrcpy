import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons

T.AbstractButton {
    id: control

    property bool compact: false

    objectName: "globalSearchField"
    implicitHeight: Theme.size.titleSearch
    implicitWidth: compact ? Theme.size.titleSearch : Theme.size.titleSearchWidth
    hoverEnabled: true
    focusPolicy: Qt.NoFocus
    text: qsTr("Search commands, settings, profiles and phones")

    Accessible.role: Accessible.Button
    Accessible.name: control.text

    background: Rectangle {
        radius: Theme.radius.md
        color: control.compact ? "transparent" : Theme.glass.well
        border.width: control.compact ? 0 : Theme.size.stroke
        border.color: Theme.glass.wellStroke

        StateLayer {
            anchors.fill: parent
            radius: parent.radius
            hovered: control.hovered
            pressed: control.down
        }
    }

    contentItem: Item {
        Icon {
            id: lens

            x: control.compact ? (parent.width - width) / 2 : Theme.space.md - Theme.space.xxs
            anchors.verticalCenter: parent.verticalCenter
            name: "search"
            size: Theme.size.iconSmall
            color: Theme.colors.textTertiary
        }

        Text {
            anchors.left: lens.right
            anchors.leftMargin: Theme.space.sm
            anchors.right: keys.left
            anchors.rightMargin: Theme.space.sm
            anchors.verticalCenter: parent.verticalCenter
            visible: !control.compact
            textFormat: Text.PlainText
            text: control.text
            elide: Text.ElideRight
            color: Theme.colors.textTertiary
            font.pixelSize: Theme.type.caption.size
        }

        Row {
            id: keys

            anchors.right: parent.right
            anchors.rightMargin: Theme.space.xs + Theme.space.xxs
            anchors.verticalCenter: parent.verticalCenter
            visible: !control.compact
            spacing: Theme.space.xxs

            Keycap {
                text: "Ctrl"
            }

            Keycap {
                text: "K"
            }
        }
    }
}
