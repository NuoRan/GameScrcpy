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

    implicitWidth: compact ? Theme.size.railItemCompact : Theme.size.railItemWidth
    implicitHeight: compact ? Theme.size.railItemCompact : Theme.size.railItemHeight
    hoverEnabled: true
    focusPolicy: Qt.NoFocus
    font: Theme.type.elevenMedium.font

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
                                       : control.hovered ? Theme.colors.textSecondary : Theme.colors.textTertiary
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: !control.compact
                topPadding: Theme.type.elevenMedium.above
                bottomPadding: Theme.type.elevenMedium.below
                textFormat: Text.PlainText
                text: control.text
                font: control.font
                lineHeightMode: Text.FixedHeight
                lineHeight: Theme.type.elevenMedium.lineHeight
                color: control.current ? Theme.colors.textPrimary
                                       : control.hovered ? Theme.colors.textSecondary : Theme.colors.textTertiary
            }
        }

        Rectangle {
            objectName: "navItemDot"
            visible: control.dot && control.badge === ""
            x: parent.width - Theme.size.railDotRight - width
            y: Theme.size.railDotTop
            width: Theme.size.railDot
            height: width
            radius: width / 2
            color: Theme.colors.accent
            border.width: 0

            Rectangle {
                anchors.fill: parent
                anchors.margins: -Theme.size.focusRing
                z: -1
                radius: width / 2
                color: Theme.glass.railDotRing
            }
        }

        Badge {
            objectName: "navItemBadge"
            visible: control.badge !== ""
            x: parent.width - Theme.size.railBadgeRight - width
            y: Theme.size.railBadgeTop
            text: control.badge
        }
    }

    background: Item {
        FocusRing {
            anchors.fill: parent
            visible: control.focusShown
            baseRadius: Theme.radius.rail
        }
    }

    Tooltip {
        wanted: control.compact && control.hovered
        text: control.text
    }
}
