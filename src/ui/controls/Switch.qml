pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme

T.Control {
    id: control

    property bool checked: false
    property string text

    readonly property bool pressed: knobArea.pressed

    signal toggled(bool checked)

    implicitWidth: control.text === "" ? Theme.size.switchWidth : Theme.size.switchWidth + gap + label.implicitWidth
    implicitHeight: Math.max(Theme.size.switchHeight, label.implicitHeight)
    padding: 0
    spacing: Theme.space.md
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    opacity: enabled ? 1 : Theme.disabledOpacity
    font.pixelSize: Theme.type.label.size

    readonly property real gap: Theme.space.md

    Accessible.role: Accessible.CheckBox
    Accessible.checkable: true
    Accessible.checked: control.checked

    function toggleTo(wanted: bool) {
        if (!control.enabled || wanted === control.checked)
            return
        control.toggled(wanted)
    }

    Keys.onSpacePressed: control.toggleTo(!control.checked)
    Keys.onReturnPressed: control.toggleTo(!control.checked)
    Keys.onEnterPressed: control.toggleTo(!control.checked)
    Accessible.onToggleAction: control.toggleTo(!control.checked)
    Accessible.onPressAction: control.toggleTo(!control.checked)

    contentItem: Item {
        implicitWidth: control.width
        implicitHeight: control.height
    }

    Text {
        id: label

        x: control.text === "" ? 0 : Theme.size.switchWidth + control.gap
        anchors.verticalCenter: parent.verticalCenter
        visible: control.text !== ""
        textFormat: Text.PlainText
        text: control.text
        font: control.font
        color: Theme.colors.textPrimary
    }

    Rectangle {
        id: track

        x: 0
        y: (control.height - height) / 2
        width: Theme.size.switchWidth
        height: Theme.size.switchHeight
        radius: height / 2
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
            radius: track.radius
            hovered: control.hovered
            pressed: knobArea.pressed
        }

        Rectangle {
            id: knob

            anchors.verticalCenter: parent.verticalCenter
            x: track.height / 2 - width / 2 + knobArea.shownRatio * (track.width - track.height)
            width: Theme.size.switchKnob
            height: width
            radius: width / 2
            color: control.checked ? Theme.colors.textOnAccent : Theme.colors.textSecondary

            Behavior on x {
                enabled: !knobArea.pressed
                NumberAnimation {
                    duration: Theme.motion.base
                    easing.type: Easing.BezierSpline
                    easing.bezierCurve: Theme.motion.emphasized
                }
            }
        }

        FocusRing {
            visible: control.visualFocus
            baseRadius: track.radius
        }
    }

    MouseArea {
        id: knobArea

        readonly property real travel: track.width - track.height
        readonly property real startX: track.height / 2
        readonly property real shownRatio: pressed ? dragRatio : (control.checked ? 1 : 0)

        property real pressRatio: 0
        property real dragRatio: 0
        property bool dragging: false

        anchors.fill: parent
        enabled: control.enabled
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton
        cursorShape: Qt.PointingHandCursor

        function ratioAt(x: real): real {
            return travel <= 0 ? (control.checked ? 1 : 0) : Math.max(0, Math.min(1, (x - startX) / travel))
        }

        onPressed: mouse => {
            control.forceActiveFocus(Qt.MouseFocusReason)
            pressRatio = control.checked ? 1 : 0
            dragRatio = pressRatio
            dragging = false
        }
        onPositionChanged: mouse => {
            if (!pressed)
                return
            const ratio = ratioAt(mouse.x)
            if (!dragging && Math.abs((ratio - pressRatio) * travel) < Application.styleHints.startDragDistance)
                return
            dragging = true
            dragRatio = ratio
        }
        onReleased: {
            const dragged = dragging
            dragging = false
            if (!dragged && !containsMouse)
                return
            control.toggleTo(dragged ? dragRatio > 0.5 : !control.checked)
        }
        onCanceled: dragging = false
    }
}