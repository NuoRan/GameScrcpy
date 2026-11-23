import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme

T.RadioButton {
    id: control

    checkable: false

    implicitWidth: text === "" ? Theme.size.checkbox : leftPadding + implicitContentWidth
    implicitHeight: Math.max(Theme.size.checkbox, implicitContentHeight)
    padding: 0
    leftPadding: text === "" ? 0 : Theme.size.checkbox + spacing
    spacing: Theme.space.sm
    hoverEnabled: true
    opacity: enabled ? 1 : Theme.disabledOpacity
    font.pixelSize: Theme.type.label.size

    Accessible.role: Accessible.RadioButton
    Accessible.checkable: true
    Accessible.checked: checked

    onClicked: {
        if (control.checked)
            return
        control.toggled()
    }
    Accessible.onPressAction: {
        if (!control.enabled || control.checked)
            return
        control.toggled()
    }

    indicator: Rectangle {
        id: ring

        x: 0
        y: (control.height - height) / 2
        implicitWidth: Theme.size.checkbox
        implicitHeight: Theme.size.checkbox
        radius: width / 2
        color: control.checked ? Theme.colors.accent : Theme.colors.bgSunken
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
            pressed: control.down
        }

        Rectangle {
            anchors.centerIn: parent
            visible: control.checked
            width: Theme.size.checkbox - 2 * Theme.space.xs - Theme.space.xxs
            height: width
            radius: width / 2
            color: Theme.colors.textOnAccent
        }

        FocusRing {
            visible: control.visualFocus
            baseRadius: ring.radius
        }
    }

    contentItem: Text {
        visible: control.text !== ""
        textFormat: Text.PlainText
        text: control.text
        font: control.font
        color: Theme.colors.textPrimary
        verticalAlignment: Text.AlignVCenter
    }
}
