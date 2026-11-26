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
    property bool onPicture: false
    readonly property bool checked: control.checkState === Qt.Checked
    readonly property bool pressed: tap.pressed

    signal toggled(bool checked)

    implicitWidth: control.text === "" ? Theme.size.check : Theme.size.check + control.spacing + label.implicitWidth
    implicitHeight: Math.max(Theme.size.check, label.implicitHeight)
    padding: 0
    spacing: Theme.space.sm
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    opacity: enabled ? 1 : Theme.disabledOpacity
    font: Theme.type.body.font

    Accessible.role: Accessible.CheckBox
    Accessible.name: control.text
    Accessible.checkable: true
    Accessible.checked: control.checked
    Accessible.checkStateMixed: control.checkState === Qt.PartiallyChecked

    function requestToggle() {
        if (!control.enabled)
            return
        control.toggled(control.checkState !== Qt.Checked)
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

        x: control.text === "" ? 0 : Theme.size.check + control.spacing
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
        width: Theme.size.check
        height: Theme.size.check
        radius: Theme.radius.check
        color: box.filled ? Theme.colors.accent : control.onPicture ? Theme.glass.checkOnPicture : "transparent"
        border.width: box.filled ? 0 : Theme.size.strokeBold
        border.color: control.onPicture ? Theme.glass.checkOnPictureEdge : Theme.colors.strokeStrong

        Behavior on color {
            ColorAnimation {
                duration: Theme.motion.fast
            }
        }

        StateLayer {
            anchors.fill: parent
            radius: box.radius
            visible: !box.filled
            hovered: control.hovered
            pressed: tap.pressed
        }

        Icon {
            anchors.centerIn: parent
            visible: box.filled
            name: control.checkState === Qt.PartiallyChecked ? "minus" : "check"
            size: Theme.size.checkIcon
            stroke: Theme.size.iconStrokeCheck
            color: Theme.colors.knob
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
