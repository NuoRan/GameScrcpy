pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons

T.Control {
    id: control

    property var model: []
    property int currentIndex: 0
    property bool small: false
    readonly property Item currentItem: {
        const items = row.children
        for (let index = 0; index < items.length; ++index) {
            if (items[index].index === control.currentIndex)
                return items[index]
        }
        return null
    }
    readonly property real naturalWidth: {
        const items = row.children
        let total = 0
        for (let index = 0; index < items.length; ++index)
            total += items[index].natural ?? 0
        return total
    }
    readonly property real squeeze: naturalWidth > 0 ? Math.min(1, availableWidth / naturalWidth) : 1

    signal activated(int index)

    function select(index: int) {
        const choice = Math.max(0, Math.min(index, segments.count - 1))
        if (choice === currentIndex || !control.usable(choice))
            return
        activated(choice)
    }

    function usable(index: int): bool {
        const entry = Array.isArray(control.model) ? control.model[index] : undefined
        return typeof entry === "string" || entry?.enabled !== false
    }

    function step(direction: int) {
        control.seek(currentIndex + direction, direction)
    }

    function seek(from: int, direction: int) {
        for (let index = from; index >= 0 && index < segments.count; index += direction) {
            if (control.usable(index)) {
                control.select(index)
                return
            }
        }
    }

    focusPolicy: Qt.StrongFocus
    hoverEnabled: true
    padding: Theme.size.segmentInset
    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: implicitContentHeight + topPadding + bottomPadding
    opacity: enabled ? 1 : Theme.disabledOpacity
    font: control.small ? Theme.type.capMedium.font : Theme.type.smallMedium.font

    Accessible.role: Accessible.PageTabList

    Keys.onLeftPressed: step(-1)
    Keys.onRightPressed: step(1)
    Keys.onPressed: event => {
        if (event.key === Qt.Key_Home) {
            seek(0, 1)
            event.accepted = true
        } else if (event.key === Qt.Key_End) {
            seek(segments.count - 1, -1)
            event.accepted = true
        }
    }

    background: Rectangle {
        id: well

        radius: Theme.radius.segment
        color: Theme.glass.well
        border.width: Theme.size.stroke
        border.color: Theme.glass.wellStroke

        FocusRing {
            visible: control.visualFocus
            baseRadius: well.radius
        }
    }

    contentItem: Item {
        implicitWidth: control.naturalWidth
        implicitHeight: row.implicitHeight

        Item {
            id: thumb

            objectName: "segmentedIndicator"
            readonly property Item target: control.currentItem

            visible: target !== null
            x: target ? target.x : 0
            width: target ? target.width : 0
            height: row.height

            Shadows {
                anchors.fill: parent
                radius: Theme.radius.segmentItem
                specs: Theme.glass.controlShadow
            }

            Rectangle {
                anchors.fill: parent
                anchors.margins: -Theme.size.stroke
                visible: !Theme.dark
                radius: Theme.radius.segmentItem + Theme.size.stroke
                color: "transparent"
                border.width: Theme.size.stroke
                border.color: Theme.glass.lightThumbEdge
            }

            Rectangle {
                anchors.fill: parent
                radius: Theme.radius.segmentItem
                color: Theme.glass.thumb

                Rectangle {
                    x: Theme.radius.segmentItem / 2
                    width: parent.width - Theme.radius.segmentItem
                    height: Theme.size.stroke
                    color: Theme.glass.glintSoft
                }
            }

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
        }

        Row {
            id: row

            Repeater {
                id: segments

                model: control.model

                delegate: T.AbstractButton {
                    id: segment

                    required property var modelData
                    required property int index
                    readonly property bool selected: index === control.currentIndex
                    readonly property bool plain: typeof modelData === "string"
                    readonly property bool available: plain || modelData.enabled !== false
                    readonly property string reason: plain ? "" : modelData.reason ?? ""
                    readonly property string iconName: plain ? "" : modelData.icon ?? ""
                    readonly property color foreground: !available ? Theme.colors.textDisabled
                                                        : selected ? Theme.colors.textPrimary
                                                                   : Theme.colors.textSecondary
                    readonly property real iconRoom: iconName !== "" ? segmentIcon.implicitWidth + spacing : 0
                    readonly property real natural: text === "" ? implicitHeight
                                                    : leftPadding + rightPadding + iconRoom + segmentText.implicitWidth

                    text: plain ? modelData : modelData.text ?? ""
                    focusPolicy: Qt.NoFocus
                    hoverEnabled: true
                    implicitHeight: control.small ? Theme.size.segmentSmall : Theme.size.segment
                    implicitWidth: natural
                    width: natural * control.squeeze
                    horizontalPadding: text === "" ? 0 : control.small ? Theme.size.segmentPaddingSmall
                                                                        : Theme.size.segmentPadding
                    verticalPadding: 0
                    spacing: Theme.space.xs + Theme.space.xxs
                    font: control.font

                    Accessible.role: Accessible.RadioButton
                    Accessible.name: text !== "" ? text : plain ? "" : modelData.description ?? ""
                    Accessible.checkable: true
                    Accessible.checked: selected
                    Accessible.selectable: true
                    Accessible.selected: selected

                    onClicked: control.select(index)

                    contentItem: Item {
                        implicitWidth: label.implicitWidth
                        implicitHeight: label.implicitHeight

                        Row {
                            id: label

                            anchors.centerIn: parent
                            spacing: segment.spacing

                            Icon {
                                id: segmentIcon

                                anchors.verticalCenter: parent.verticalCenter
                                visible: segment.iconName !== ""
                                name: segment.iconName
                                color: segment.foreground
                            }

                            Text {
                                id: segmentText

                                anchors.verticalCenter: parent.verticalCenter
                                width: Math.max(0, Math.min(implicitWidth, segment.availableWidth - segment.iconRoom))
                                visible: segment.text !== ""
                                textFormat: Text.PlainText
                                text: segment.text
                                elide: Text.ElideRight
                                font: segment.font
                                color: segment.foreground
                            }
                        }
                    }

                    background: StateLayer {
                        radius: Theme.radius.segmentItem
                        hovered: segment.hovered && !segment.selected && segment.available
                        pressed: segment.down && !segment.selected && segment.available
                    }

                    Tooltip {
                        objectName: "segmentReason"
                        y: segment.height + Theme.space.sm
                        text: segment.reason
                        wanted: segment.hovered && !segment.available && segment.reason !== ""
                    }
                }
            }
        }
    }
}
