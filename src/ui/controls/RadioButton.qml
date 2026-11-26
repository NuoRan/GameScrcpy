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

    implicitWidth: control.text === "" ? Theme.size.check : Theme.size.check + control.spacing + label.implicitWidth
    implicitHeight: Math.max(Theme.size.check, label.implicitHeight)
    padding: 0
    spacing: Theme.space.sm
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    opacity: enabled ? 1 : Theme.disabledOpacity
    font: Theme.type.body.font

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

        x: control.text === "" ? 0 : Theme.size.check + control.spacing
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
        width: Theme.size.check
        height: Theme.size.check
        radius: width / 2
        color: "transparent"
        border.width: control.checked ? Theme.size.radioDot : Theme.size.strokeBold
        border.color: control.checked ? Theme.colors.accent : Theme.colors.strokeStrong

        Behavior on border.width {
            NumberAnimation {
                duration: Theme.motion.fast
            }
        }

        StateLayer {
            anchors.fill: parent
            radius: ring.radius
            visible: !control.checked
            hovered: control.hovered
            pressed: tap.pressed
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
