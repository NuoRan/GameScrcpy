pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons

T.Control {
    id: control

    property string text
    property int checkState: Qt.Unchecked
    property bool tristate: false
    readonly property bool checked: control.checkState === Qt.Checked

    signal toggled(bool checked)

    implicitWidth: control.text === "" ? Theme.size.checkbox : Theme.size.checkbox + control.spacing + label.implicitWidth
    implicitHeight: Math.max(Theme.size.checkbox, label.implicitHeight)
    padding: 0
    spacing: Theme.space.sm
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    opacity: enabled ? 1 : Theme.disabledOpacity
    font.pixelSize: Theme.type.label.size

    Accessible.role: Accessible.CheckBox
    Accessible.checkable: true
    Accessible.checked: control.checked
    Accessible.checkStateMixed: control.checkState === Qt.PartiallyChecked

    function requestToggle() {
        if (!control.enabled)
            return
        const next = control.tristate ? (control.checkState + 1) % 3
                                      : (control.checkState === Qt.Checked ? Qt.Unchecked : Qt.Checked)
        control.toggled(next === Qt.Checked)
    }

    Keys.onSpacePressed: control.requestToggle()
    Keys.onReturnPressed: control.requestToggle()
    Keys.onEnterPressed: control.requestToggle()
    Accessible.onToggleAction: control.requestToggle()
    Accessible.onPressAction: control.requestToggle()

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
        id: box

        readonly property bool filled: control.checkState !== Qt.Unchecked

        x: 0
        y: (control.height - height) / 2
        width: Theme.size.checkbox
        height: Theme.size.checkbox
        radius: Theme.radius.xs
        color: filled ? Theme.colors.accent : Theme.colors.bgSunken
        border.width: filled ? 0 : Theme.size.stroke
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
            radius: box.radius
            hovered: control.hovered
            pressed: tap.pressed
        }

        Icon {
            anchors.centerIn: parent
            visible: box.filled
            name: control.checkState === Qt.PartiallyChecked ? "minus" : "check"
            size: Theme.size.checkbox - Theme.space.xs
            color: Theme.colors.textOnAccent
        }

        FocusRing {
            visible: control.visualFocus
            baseRadius: box.radius
        }
    }

    TapHandler {
        id: tap

        onTapped: {
            control.forceActiveFocus(Qt.MouseFocusReason)
            control.requestToggle()
        }
    }
}