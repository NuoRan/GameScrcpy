import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons

T.MenuItem {
    id: control

    property string iconName
    property string shortcut
    property string hint
    property string description
    property bool danger: false
    property bool choice: false
    property bool chosen: false
    property bool toggle: false
    property bool opensMenu: control.subMenu !== null

    readonly property color foreground: {
        if (!enabled)
            return Theme.colors.textDisabled
        return danger ? Theme.colors.dangerText : Theme.colors.textPrimary
    }
    readonly property bool marked: checkable ? checked : choice && chosen
    readonly property bool marks: (checkable || choice) && !toggle
    readonly property string namedIcon: control.iconName !== "" ? control.iconName
                                                                  : ((control.subMenu as Menu)?.iconName ?? "")

    activeFocusOnTab: control.visible || control.activeFocus
    Accessible.name: control.text
    Accessible.description: [control.description, control.hint].filter(part => part !== "").join(" ")
    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: description === "" ? Theme.size.menuItem
                                        : Theme.size.menuItem + Theme.type.cap.lineHeight
    height: visible || parent === null || !parent.visible ? implicitHeight : 0
    horizontalPadding: Theme.size.menuItemPadding
    verticalPadding: 0
    spacing: Theme.size.menuGap
    hoverEnabled: true
    font: Theme.type.text13.font

    contentItem: Item {
        implicitWidth: row.implicitWidth
                       + (keys.visible ? Theme.size.menuKeyGap + keys.implicitWidth : 0)
                       + (control.opensMenu ? Theme.size.menuKeyGap + Theme.size.icon : 0)
                       + (control.toggle ? Theme.size.menuKeyGap + toggleSwitch.implicitWidth : 0)
        implicitHeight: row.implicitHeight

        Row {
            id: row

            anchors.verticalCenter: parent.verticalCenter
            spacing: control.spacing

            Item {
                objectName: "checkMark"
                anchors.verticalCenter: parent.verticalCenter
                visible: control.marks
                width: Theme.size.menuCheck
                height: Theme.size.icon

                Icon {
                    anchors.centerIn: parent
                    visible: control.marked
                    name: "check"
                    color: Theme.colors.textSecondary
                }
            }

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                visible: control.namedIcon !== ""
                name: control.namedIcon
                color: control.danger ? Theme.colors.dangerText : Theme.colors.textSecondary
            }

            Column {
                anchors.verticalCenter: parent.verticalCenter

                Text {
                    textFormat: Text.PlainText
                    text: control.text
                    font: control.font
                    color: control.foreground
                }

                Text {
                    objectName: "description"
                    visible: control.description !== ""
                    textFormat: Text.PlainText
                    text: control.description
                    color: control.enabled ? Theme.colors.textTertiary : Theme.colors.textDisabled
                    font: Theme.type.cap.font
                }
            }
        }

        Icon {
            objectName: "subMenuArrow"
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            visible: control.opensMenu
            name: "cr"
            color: Theme.colors.textSecondary
        }

        Text {
            id: keys

            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            visible: control.shortcut !== "" && !control.opensMenu && !control.toggle
            textFormat: Text.PlainText
            text: control.shortcut
            color: Theme.colors.textTertiary
            font: Theme.type.cap.font
        }

        Switch {
            id: toggleSwitch

            objectName: "menuSwitch"
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            visible: control.toggle
            enabled: control.enabled
            focusPolicy: Qt.NoFocus
            checked: control.chosen
            Accessible.ignored: true

            MouseArea {
                anchors.fill: parent
                onClicked: control.click()
            }
        }
    }

    background: Rectangle {
        radius: Theme.radius.md
        color: control.highlighted && (control.hovered || control.visualFocus
                                       || (control.subMenu !== null && control.subMenu.visible))
               ? Theme.colors.stateSelected : "transparent"
    }

    Tooltip {
        objectName: "hint"
        text: control.hint
        wanted: control.hint !== "" && control.hovered
    }
}
