pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons

T.Control {
    id: control

    property var model: []
    property int currentIndex: 0
    property bool underline: false
    property bool divided: true
    readonly property Item currentItem: {
        const items = row.children
        for (let index = 0; index < items.length; ++index) {
            if (items[index].index === control.currentIndex)
                return items[index]
        }
        return null
    }

    signal activated(int index)

    function select(index: int) {
        const choice = Math.max(0, Math.min(index, tabs.count - 1))
        if (choice === currentIndex)
            return
        activated(choice)
    }

    function step(direction: int) {
        if (tabs.count === 0)
            return
        select((currentIndex + direction + tabs.count) % tabs.count)
    }

    focusPolicy: Qt.StrongFocus
    hoverEnabled: true
    padding: control.underline ? 0 : Theme.size.tabsInset
    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: implicitContentHeight + topPadding + bottomPadding
    opacity: enabled ? 1 : Theme.disabledOpacity
    font: control.underline ? Theme.type.label.font : Theme.type.smallMedium.font

    Accessible.role: Accessible.PageTabList

    Keys.onLeftPressed: step(-1)
    Keys.onRightPressed: step(1)
    Keys.onPressed: event => {
        if (event.key === Qt.Key_Home) {
            select(0)
            event.accepted = true
        } else if (event.key === Qt.Key_End) {
            select(tabs.count - 1)
            event.accepted = true
        }
    }

    background: Item {
        Rectangle {
            id: well

            anchors.fill: parent
            visible: !control.underline
            radius: Theme.radius.tabs
            color: Theme.glass.well
            border.width: Theme.size.stroke
            border.color: Theme.glass.wellStroke
        }

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            visible: control.underline && control.divided
            height: Theme.size.stroke
            color: Theme.glass.divider
        }

        FocusRing {
            visible: control.visualFocus
            baseRadius: control.underline ? Theme.radius.sm : Theme.radius.tabs
        }
    }

    contentItem: Item {
        implicitWidth: row.implicitWidth
        implicitHeight: control.underline ? Theme.size.underlineTab : Theme.size.tab

        Item {
            id: current

            readonly property Item target: control.currentItem

            visible: target !== null
            x: target ? target.x : 0
            width: target ? target.width : 0
            height: parent.height

            Behavior on x {
                NumberAnimation {
                    duration: Theme.motion.smooth
                    easing.type: Easing.OutBack
                    easing.overshoot: Theme.motion.overshoot
                }
            }
            Behavior on width {
                NumberAnimation {
                    duration: Theme.motion.smooth
                    easing.type: Easing.OutBack
                    easing.overshoot: Theme.motion.overshoot
                }
            }

            Shadows {
                anchors.fill: parent
                visible: !control.underline
                radius: Theme.radius.md
                specs: Theme.glass.controlShadow
            }

            Rectangle {
                id: pill

                objectName: "tabIndicator"
                anchors.fill: control.underline ? undefined : parent
                anchors.left: control.underline ? parent.left : undefined
                anchors.right: control.underline ? parent.right : undefined
                anchors.bottom: control.underline ? parent.bottom : undefined
                height: control.underline ? Theme.size.underline : parent.height
                radius: control.underline ? Theme.size.underline / 2 : Theme.radius.md
                color: control.underline ? Theme.colors.accent : Theme.glass.thumb
            }
        }

        Row {
            id: row

            objectName: "tabsRow"
            height: parent.height
            spacing: control.underline ? Theme.size.underlineTabGap : Theme.space.xxs

            Repeater {
                id: tabs

                model: control.model

                delegate: T.AbstractButton {
                    id: tab

                    required property var modelData
                    required property int index
                    readonly property bool selected: index === control.currentIndex
                    readonly property bool plain: typeof modelData === "string"
                    readonly property var count: plain ? undefined : modelData.count
                    readonly property var badge: plain ? undefined : modelData.badge
                    readonly property string iconName: plain ? "" : modelData.icon ?? ""
                    readonly property color foreground: selected ? Theme.colors.textPrimary : Theme.colors.textSecondary

                    text: plain ? modelData : modelData.text ?? ""
                    focusPolicy: Qt.NoFocus
                    hoverEnabled: true
                    height: row.height
                    implicitWidth: implicitContentWidth + leftPadding + rightPadding
                    padding: 0
                    horizontalPadding: control.underline ? 0 : Theme.space.md
                    spacing: Theme.space.xs + Theme.space.xxs
                    font: control.font

                    Accessible.role: Accessible.PageTab
                    Accessible.name: text
                    Accessible.checkable: true
                    Accessible.checked: selected
                    Accessible.selectable: true
                    Accessible.selected: selected

                    onClicked: control.select(index)

                    contentItem: Row {
                        spacing: tab.spacing

                        Icon {
                            anchors.verticalCenter: parent.verticalCenter
                            visible: tab.iconName !== ""
                            name: tab.iconName
                            color: tab.foreground
                        }

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            textFormat: Text.PlainText
                            text: tab.text
                            font: tab.font
                            color: tab.foreground
                        }

                        Badge {
                            objectName: "tabCount"
                            anchors.verticalCenter: parent.verticalCenter
                            visible: tab.count !== undefined
                            neutral: true
                            text: tab.count !== undefined ? String(tab.count) : ""
                        }

                        Badge {
                            anchors.verticalCenter: parent.verticalCenter
                            visible: tab.badge !== undefined
                            text: tab.badge !== undefined ? String(tab.badge) : ""
                        }
                    }

                    background: StateLayer {
                        visible: !control.underline
                        radius: Theme.radius.md
                        hovered: tab.hovered && !tab.selected
                        pressed: tab.down && !tab.selected
                    }
                }
            }
        }
    }
}
