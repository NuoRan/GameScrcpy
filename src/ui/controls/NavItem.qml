import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons

T.AbstractButton {
    id: control

    property string iconName
    property string iconPath
    property bool current: false
    property bool focusShown: false
    property bool compact: false
    property string badge
    property bool dot: false

    implicitWidth: compact ? Theme.size.navItemCompact : Theme.size.navItemWidth
    implicitHeight: compact ? Theme.size.navItemCompact : Theme.size.navItemHeight
    hoverEnabled: true
    focusPolicy: Qt.NoFocus
    font.pixelSize: Theme.type.navLabel.size
    font.weight: Theme.type.navLabel.weight

    Accessible.role: Accessible.PageTab
    Accessible.name: control.badge !== "" ? control.text + " · " + control.badge : control.text
    Accessible.selectable: true
    Accessible.selected: current

    contentItem: Item {
        Column {
            anchors.centerIn: parent
            spacing: Theme.space.xs

            Icon {
                anchors.horizontalCenter: parent.horizontalCenter
                name: control.iconName
                customPath: control.iconPath
                size: Theme.size.iconLarge
                color: control.current ? Theme.colors.accentText
                                       : control.hovered ? Theme.colors.textPrimary : Theme.colors.textTertiary
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: !control.compact
                textFormat: Text.PlainText
                text: control.text
                font: control.font
                color: control.current || control.hovered ? Theme.colors.textPrimary : Theme.colors.textTertiary
            }
        }

        Rectangle {
            objectName: "navItemDot"
            visible: control.dot && control.badge === ""
            x: parent.width / 2 + Theme.size.iconLarge / 2 - width / 2
            y: Theme.space.sm
            width: Theme.size.navBadgeDot
            height: width
            radius: width / 2
            color: Theme.colors.accent
        }

        Rectangle {
            objectName: "navItemBadge"
            visible: control.badge !== ""
            x: parent.width / 2 + Theme.size.iconLarge / 2 - Theme.space.xs
            y: Theme.space.xs + Theme.space.xxs
            width: Math.max(height, badgeText.implicitWidth + Theme.space.sm)
            height: Theme.size.iconSmall
            radius: height / 2
            color: Theme.colors.accent

            Text {
                id: badgeText

                anchors.centerIn: parent
                textFormat: Text.PlainText
                text: control.badge
                color: Theme.colors.knob
                font.pixelSize: Theme.type.badge.size
                font.weight: Theme.type.badge.weight
            }
        }
    }

    background: Rectangle {
        id: face

        radius: Theme.radius.lg
        color: "transparent"

        StateLayer {
            anchors.fill: parent
            radius: face.radius
            hovered: control.hovered && !control.current
            pressed: control.down
        }

        FocusRing {
            visible: control.focusShown
            baseRadius: face.radius
        }
    }

    Tooltip {
        wanted: control.compact && control.hovered
        text: control.text
    }
}
