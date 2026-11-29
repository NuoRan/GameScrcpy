pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons

T.AbstractButton {
    id: control

    property string title
    property string info
    property Component extra: null
    property color tint: Theme.colors.textTertiary
    property bool pinned: false
    property int delay: Theme.motion.infoDelay
    property bool focusRingReached: false
    readonly property bool shown: bubble.visible

    onVisualFocusChanged: if (visualFocus) control.focusRingReached = true
    Component.onCompleted: if (visualFocus) control.focusRingReached = true

    function toggle() {
        pinned = !pinned
        if (pinned)
            bubble.open()
        else
            bubble.close()
    }

    implicitWidth: Theme.size.infoDot
    implicitHeight: Theme.size.infoDot
    padding: 0
    hoverEnabled: true
    focusPolicy: Qt.TabFocus

    Accessible.role: Accessible.Button
    Accessible.name: qsTr("About “%1”").arg(title)
    Accessible.description: info

    onClicked: {
        if (!activeFocus)
            forceActiveFocus(Qt.MouseFocusReason)
        toggle()
    }
    onVisibleChanged: {
        if (!visible)
            bubble.close()
    }
    onActiveFocusChanged: {
        if (!activeFocus && pinned)
            bubble.close()
    }
    onHoveredChanged: {
        if (hovered) {
            showSoon.restart()
            return
        }
        showSoon.stop()
        if (!pinned)
            bubble.close()
    }
    Keys.onReturnPressed: toggle()
    Keys.onEnterPressed: toggle()
    Keys.onEscapePressed: event => {
        event.accepted = bubble.visible
        bubble.close()
    }

    Timer {
        id: showSoon

        interval: control.delay
        onTriggered: {
            if (control.hovered)
                bubble.open()
        }
    }

    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            name: "info"
            size: Theme.size.iconSmall
            color: control.pinned ? Theme.colors.accentText
                                  : control.hovered ? Theme.colors.textSecondary : control.tint
        }
    }

    background: Item {
        Loader {
            anchors.fill: parent
            active: control.focusRingReached
            sourceComponent: FocusRing {
                objectName: "focusRing"
                visible: control.visualFocus
                baseRadius: Theme.size.infoDot / 2
            }
        }
    }

    T.Popup {
        id: bubble

        readonly property PopupFollower follower: PopupFollower {
            target: bubble
            dismissible: true
            pressOutside: control.pinned ? PopupFollower.Closes : PopupFollower.ClosesOutsideParent
        }

        objectName: "bubble"
        x: 0
        y: control.height + Theme.space.md
        width: Theme.size.tipWidth
        implicitHeight: implicitContentHeight + topPadding + bottomPadding
        margins: Theme.space.sm
        topPadding: Theme.size.tipPaddingV
        bottomPadding: Theme.size.tipPaddingV
        leftPadding: Theme.size.tipPaddingH
        rightPadding: Theme.size.tipPaddingH
        modal: control.pinned && !bubble.follower.passesInput
        dim: false
        closePolicy: T.Popup.CloseOnEscape
        onClosed: control.pinned = false

        background: PopupSurface {
            radius: Theme.radius.tip
        }

        enter: Transition {
            NumberAnimation {
                property: "opacity"
                from: 0
                to: 1
                duration: Theme.motion.fadeIn
            }
        }

        contentItem: Column {
            spacing: Theme.space.xxs + Theme.size.stroke
            Accessible.role: Accessible.Grouping
            Accessible.name: control.title !== "" ? control.title : control.info

            Text {
                objectName: "bubbleTitle"
                width: parent.width
                visible: control.title !== ""
                textFormat: Text.PlainText
                text: control.title
                color: Theme.colors.textPrimary
                font: Theme.type.strong13.font
                wrapMode: Text.Wrap
                Accessible.role: Accessible.StaticText
                Accessible.name: control.title
            }

            Text {
                objectName: "bubbleText"
                width: parent.width
                visible: control.info !== ""
                textFormat: Text.PlainText
                text: control.info
                color: Theme.colors.textSecondary
                font: Theme.type.small.font
                lineHeight: Theme.type.small.lineHeight
                lineHeightMode: Text.FixedHeight
                wrapMode: Text.Wrap
                Accessible.role: Accessible.StaticText
                Accessible.name: control.info
            }

            Loader {
                width: parent.width
                active: control.extra !== null && bubble.visible
                sourceComponent: control.extra
            }

            Item {
                width: parent.width
                height: Theme.space.xxs
                visible: control.pinned
            }

            Row {
                visible: control.pinned
                spacing: Theme.space.xs + Theme.space.xxs

                Keycap {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "Esc"
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: qsTr("Close")
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                }
            }
        }
    }
}
