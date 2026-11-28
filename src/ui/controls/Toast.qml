pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons

T.Popup {
    id: control

    component ActionText: T.AbstractButton {
        id: act

        anchors.verticalCenter: parent ? parent.verticalCenter : undefined
        width: visible ? implicitWidth : 0
        implicitWidth: actLabel.implicitWidth + 2 * Theme.space.sm
        implicitHeight: Theme.size.buttonTiny
        focusPolicy: Qt.NoFocus
        hoverEnabled: true

        Accessible.role: Accessible.Button
        Accessible.name: act.text

        contentItem: Text {
            id: actLabel

            textFormat: Text.PlainText
            text: act.text
            font: Theme.type.strong13.font
            color: Theme.colors.accentText
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }

        background: Rectangle {
            radius: Theme.radius.sm
            color: act.pressed ? Theme.colors.statePress : act.hovered ? Theme.colors.stateHover : "transparent"
        }
    }

    property string text
    property string tone: "info"
    property string actionText
    property string secondActionText
    property string iconName
    property var keys: []
    property bool capsule: false
    property bool closable: false
    property int actionDuration: Theme.motion.undoStay
    readonly property bool hovered: toastHover.hovered
    property int duration: Math.min(3 * Theme.motion.toastStay, Math.max(Theme.motion.toastStay, 150 * text.length))
    readonly property real widest: parent ? Math.min(Theme.size.toastMaxWidth, parent.width - 2 * Theme.space.sm)
                                          : Theme.size.toastMaxWidth
    readonly property bool trailing: actionText !== "" || secondActionText !== "" || closable

    readonly property color toneColor: {
        switch (tone) {
        case "ok":
            return Theme.colors.successText
        case "warn":
            return Theme.colors.warningText
        case "bad":
            return Theme.colors.dangerText
        default:
            return Theme.colors.textPrimary
        }
    }

    signal actionTriggered()
    signal secondActionTriggered()

    function show(message: string, kind: string) {
        text = message
        tone = kind
        open()
    }

    parent: T.Overlay.overlay
    x: parent ? (parent.width - width) / 2 : 0
    y: parent ? parent.height - height - Theme.space.xxl - ToastStack.below(control) : 0
    implicitWidth: Math.min(widest, implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Theme.size.toast
    leftPadding: control.capsule ? Theme.space.lg : Theme.size.toastLeft
    rightPadding: control.capsule ? Theme.space.lg : control.trailing ? Theme.size.toastRight : Theme.size.toastLeft
    verticalPadding: 0
    modal: false
    focus: false
    closePolicy: T.Popup.NoAutoClose
    onAboutToShow: ToastStack.show(control)
    onClosed: ToastStack.hide(control)
    Component.onDestruction: ToastStack.hide(control)

    contentItem: Row {
        spacing: Theme.space.md - Theme.space.xxs

        Accessible.role: Accessible.AlertMessage
        Accessible.name: control.text

        Icon {
            id: badge

            objectName: "iconBadge"
            anchors.verticalCenter: parent.verticalCenter
            visible: control.iconName !== ""
            name: control.iconName
            color: control.toneColor
        }

        Row {
            id: keyRow

            anchors.verticalCenter: parent.verticalCenter
            visible: control.keys.length > 0
            spacing: Theme.size.kbdGap

            Repeater {
                model: control.keys

                delegate: Keycap {
                    required property string modelData

                    text: modelData
                }
            }
        }

        Text {
            objectName: "message"
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth, control.widest - control.leftPadding - control.rightPadding
                            - (badge.visible ? badge.width + parent.spacing : 0)
                            - (keyRow.visible ? keyRow.width + parent.spacing : 0)
                            - (action.visible ? action.width + parent.spacing : 0)
                            - (secondAction.visible ? secondAction.width + parent.spacing : 0)
                            - (dismiss.visible ? dismiss.width + parent.spacing : 0))
            textFormat: Text.PlainText
            text: control.text
            color: Theme.colors.textPrimary
            font: Theme.type.text13.font
            elide: Text.ElideRight
        }

        ActionText {
            id: action

            objectName: "action"
            visible: control.actionText !== ""
            text: control.actionText
            onClicked: {
                control.actionTriggered()
                control.close()
            }
        }

        ActionText {
            id: secondAction

            objectName: "secondAction"
            visible: control.secondActionText !== ""
            text: control.secondActionText
            onClicked: {
                control.secondActionTriggered()
                control.close()
            }
        }

        Button {
            id: dismiss

            objectName: "dismiss"
            anchors.verticalCenter: parent.verticalCenter
            visible: control.closable
            width: visible ? implicitWidth : 0
            tone: "ghost"
            tiny: true
            iconName: "x"
            description: qsTr("Dismiss")
            focusPolicy: Qt.NoFocus
            onClicked: control.close()
        }
    }

    background: PopupSurface {
        radius: height / 2

        HoverHandler {
            id: toastHover
        }
    }

    Timer {
        readonly property bool acting: control.actionText !== "" || control.secondActionText !== ""

        interval: acting ? control.actionDuration : control.duration
        running: control.opened && !control.hovered && (!acting || control.actionDuration > 0)
        onTriggered: control.close()
    }

    enter: Transition {
        ParallelAnimation {
            NumberAnimation {
                property: "opacity"
                from: 0
                to: 1
                duration: Theme.motion.snappy
            }
            NumberAnimation {
                property: "scale"
                from: Theme.motion.enterScale
                to: 1
                duration: Theme.motion.slow
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.spring
            }
        }
    }
    exit: Transition {
        NumberAnimation {
            property: "opacity"
            to: 0
            duration: Theme.motion.fast
        }
    }
}
