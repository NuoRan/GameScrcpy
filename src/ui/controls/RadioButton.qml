pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme

T.Control {
    id: control

    property string text
    property bool checked: false
    readonly property bool pressed: tap.pressed

    signal toggled(bool checked)

    implicitWidth: control.text === "" ? Theme.size.checkbox : Theme.size.checkbox + Theme.space.sm + label.implicitWidth
    implicitHeight: Math.max(Theme.size.checkbox, label.implicitHeight)
    padding: 0
    spacing: Theme.space.sm
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    opacity: enabled ? 1 : Theme.disabledOpacity
    font.pixelSize: Theme.type.label.size

    Accessible.role: Accessible.RadioButton
    Accessible.name: control.text
    Accessible.checkable: true
    Accessible.checked: control.checked

    function choose() {
        if (!control.enabled || control.checked)
            return
        control.toggled(true)
    }

    Keys.onSpacePressed: control.choose()
    Keys.onReturnPressed: control.choose()
    Keys.onEnterPressed: control.choose()
    Accessible.onToggleAction: control.choose()
    Accessible.onPressAction: control.choose()

    contentItem: Item {
        implicitWidth: control.width
        implicitHeight: control.height
    }

    Text {
        id: label

        x: control.text === "" ? 0 : Theme.size.checkbox + control.spacing
        anchors.verticalCenter: parent.verticalCenter
        visible: control.text !== ""
        textFormat: Text.PlainText
        text: control.text
        font: control.font
        color: Theme.colors.textPrimary
    }

    Rectangle {
        id: ring

        x: 0
        y: (control.height - height) / 2
        width: Theme.size.checkbox
        height: Theme.size.checkbox
        radius: width / 2
        color: control.checked ? Theme.colors.accent : Theme.glass.well
        border.width: control.checked ? 0 : Theme.size.stroke
        border.color: Theme.colors.strokeStrong

        Behavior on color {
            ColorAnimation {
                duration: Theme.motion.fast
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
        }

        StateLayer {
            anchors.fill: parent
            radius: ring.radius
            hovered: control.hovered
            pressed: tap.pressed
        }

        Rectangle {
            anchors.centerIn: parent
            visible: control.checked
            width: Theme.size.checkbox - 2 * Theme.space.xs - Theme.space.xxs
            height: width
            radius: width / 2
            color: Theme.colors.textOnAccent
            scale: control.checked ? 1 : Theme.motion.popScale

            Behavior on scale {
                NumberAnimation {
                    duration: Theme.motion.bouncy
                    easing.type: Easing.OutBack
                    easing.overshoot: Theme.motion.overshoot
                }
            }
        }

        FocusRing {
            visible: control.visualFocus
            baseRadius: ring.radius
        }
    }

    TapHandler {
        id: tap

        onTapped: {
            control.forceActiveFocus(Qt.MouseFocusReason)
            control.choose()
        }
    }
}