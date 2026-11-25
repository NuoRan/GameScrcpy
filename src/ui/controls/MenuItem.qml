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

    readonly property color foreground: {
        if (!enabled)
            return Theme.colors.textDisabled
        return danger ? Theme.colors.dangerText : Theme.colors.textPrimary
    }
    readonly property bool marked: checkable ? checked : choice && chosen
    readonly property string namedIcon: control.iconName !== "" ? control.iconName
                                                                  : ((control.subMenu as Menu)?.iconName ?? "")
    readonly property string shownIcon: checkable || choice ? (marked ? "check" : "") : namedIcon

    activeFocusOnTab: control.visible || control.activeFocus
    Accessible.name: control.text
    Accessible.description: [control.description, control.hint].filter(part => part !== "").join(" ")
    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: description === "" ? Theme.size.menuItem : Theme.size.menuItem + Theme.type.caption.lineHeight
    height: visible || parent === null || !parent.visible ? implicitHeight : 0
    horizontalPadding: Theme.space.sm + Theme.space.xxs
    verticalPadding: 0
    spacing: Theme.space.sm + Theme.space.xxs
    hoverEnabled: true
    font.pixelSize: Theme.type.label.size

    contentItem: Item {
        implicitWidth: row.implicitWidth + (control.shortcut !== "" ? Theme.space.xxl + keys.implicitWidth : 0)
                       + (control.subMenu !== null ? Theme.space.xxl + Theme.size.iconSmall : 0)
        implicitHeight: row.implicitHeight

        Row {
            id: row

            anchors.verticalCenter: parent.verticalCenter
            spacing: control.spacing

            Item {
                anchors.verticalCenter: parent.verticalCenter
                visible: control.namedIcon !== "" || control.checkable || control.choice
                width: Theme.size.iconSmall
                height: Theme.size.iconSmall

                Icon {
                    anchors.fill: parent
                    name: control.shownIcon
                    size: Theme.size.iconSmall
                    color: control.danger ? Theme.colors.dangerText
                         : control.checkable || control.choice ? Theme.colors.accentText : Theme.colors.textSecondary
                }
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
                    font.pixelSize: Theme.type.caption.size
                }
            }
        }

        Icon {
            objectName: "subMenuArrow"
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            visible: control.subMenu !== null
            name: "chevron-right"
            size: Theme.size.iconSmall
            color: control.enabled ? Theme.colors.textTertiary : Theme.colors.textDisabled
        }

        Text {
            id: keys

            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            visible: control.shortcut !== "" && control.subMenu === null
            textFormat: Text.PlainText
            text: control.shortcut
            color: Theme.colors.textTertiary
            font.pixelSize: Theme.type.caption.size
        }
    }

    background: Rectangle {
        radius: Theme.radius.md
        color: !control.highlighted ? "transparent"
             : control.visualFocus ? Theme.colors.accentSubtle : Theme.colors.stateSelected
    }

    Tooltip {
        objectName: "hint"
        text: control.hint
        wanted: control.hint !== "" && control.hovered
    }
}
