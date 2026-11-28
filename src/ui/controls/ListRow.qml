import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons

T.AbstractButton {
    id: control

    property string iconName
    property string iconPath
    property color iconColor: control.sideNav && control.current ? Theme.colors.accentText : Theme.colors.textSecondary
    property string tileTone
    property string detail
    property string note
    property bool current: false
    property bool sideNav: false
    property bool treeStyle: false
    property int depth: 0
    property bool markerSlot: false
    property color marker: "transparent"
    default property alias trailing: trailingRow.data
    property alias overlay: overlayItem.data

    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: control.treeStyle ? Theme.size.treeRow : control.sideNav ? Theme.size.sideNavRow : Theme.size.listRow
    leftPadding: Theme.space.md - Theme.space.xxs + (control.depth > 0 ? control.depth * Theme.size.treeStep : 0)
    rightPadding: Theme.space.md - Theme.space.xxs
    spacing: control.treeStyle ? Theme.space.sm : Theme.space.md - Theme.space.xxs
    hoverEnabled: true
    font: control.treeStyle ? Theme.type.small.font : Theme.type.text13.font

    Accessible.role: Accessible.ListItem
    Accessible.name: control.text
    Accessible.selectable: true
    Accessible.selected: control.current

    contentItem: Item {
        implicitWidth: lead.implicitWidth + (trailingRow.visibleChildren.length > 0 || control.detail !== ""
                                              ? control.spacing + trailingRow.implicitWidth + detailText.implicitWidth : 0)
        implicitHeight: lead.implicitHeight

        Row {
            id: lead

            anchors.left: parent.left
            anchors.right: ends.left
            anchors.rightMargin: control.spacing
            anchors.verticalCenter: parent.verticalCenter
            spacing: control.spacing

            Rectangle {
                objectName: "marker"
                anchors.verticalCenter: parent.verticalCenter
                visible: control.markerSlot
                width: Theme.size.conflictMark
                height: width
                radius: width / 2
                color: control.marker
            }

            Tile {
                objectName: "rowTile"
                anchors.verticalCenter: parent.verticalCenter
                visible: control.tileTone !== ""
                small: true
                iconName: control.iconName
                iconPath: control.iconPath
                tone: control.tileTone
                ink: control.sideNav && control.current ? Theme.colors.accentText : Theme.toneInk(control.tileTone)
            }

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                visible: control.tileTone === "" && (control.iconName !== "" || control.iconPath !== "")
                name: control.iconName
                customPath: control.iconPath
                color: control.iconColor
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, lead.width - x)
                textFormat: Text.PlainText
                text: control.text
                font: control.font
                color: control.enabled ? Theme.colors.textPrimary : Theme.colors.textDisabled
                elide: Text.ElideRight
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: control.note !== ""
                textFormat: Text.PlainText
                text: control.note
                font: Theme.type.cap.figures
                color: Theme.colors.textTertiary
                elide: Text.ElideRight
            }
        }

        Row {
            id: ends

            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.sm

            Row {
                id: trailingRow

                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.xs
            }

            Text {
                id: detailText

                anchors.verticalCenter: parent.verticalCenter
                visible: control.detail !== ""
                textFormat: Text.PlainText
                text: control.detail
                font: Theme.type.cap.figures
                color: Theme.colors.textTertiary
            }
        }
    }

    background: Item {
        Shadows {
            anchors.fill: parent
            visible: control.sideNav && control.current
            radius: Theme.radius.md
            specs: Theme.glass.controlShadow
        }

        Rectangle {
            anchors.fill: parent
            radius: Theme.radius.md
            color: control.current ? (control.sideNav ? Theme.glass.navPill : Theme.colors.stateSelected)
                 : control.down ? Theme.colors.statePress
                 : control.hovered ? Theme.colors.stateHover : "transparent"
        }

        FocusRing {
            anchors.fill: parent
            visible: control.visualFocus
            baseRadius: Theme.radius.md
        }
    }

    Item {
        id: overlayItem

        anchors.fill: parent
    }
}
