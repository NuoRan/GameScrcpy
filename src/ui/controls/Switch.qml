pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme

T.Control {
    id: control

    property bool checked: false
    property string text

    readonly property bool pressed: knobArea.pressed
    readonly property real gap: Theme.space.md

    signal toggled(bool checked)

    implicitWidth: control.text === "" ? Theme.size.switchWidth : Theme.size.switchWidth + gap + label.implicitWidth
    implicitHeight: Math.max(Theme.size.switchHeight, label.implicitHeight)
    padding: 0
    spacing: Theme.space.md
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    opacity: enabled ? 1 : Theme.switchDisabledOpacity
    font: Theme.type.text13.font

    Accessible.role: Accessible.CheckBox
    Accessible.name: control.text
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
        color: control.checked ? Theme.colors.accent : Theme.glass.well
        border.width: control.checked ? 0 : Theme.size.stroke
        border.color: Theme.colors.strokeStrong

        Behavior on color {
            ColorAnimation {
                duration: Theme.motion.fast
            }
        }

        Rectangle {
            id: knob

            objectName: "knob"
            anchors.verticalCenter: parent.verticalCenter
            x: Theme.size.switchInset + knobArea.shownRatio * (track.width - width - 2 * Theme.size.switchInset)
            width: Theme.size.switchKnob
            height: width
            radius: width / 2
            color: control.checked ? Theme.colors.knob : Theme.colors.textSecondary

            Behavior on x {
                enabled: !knobArea.pressed

                NumberAnimation {
                    duration: Theme.motion.slow
                    easing.type: Easing.BezierSpline
                    easing.bezierCurve: Theme.motion.spring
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

        readonly property real travel: track.width - Theme.size.switchKnob - 2 * Theme.size.switchInset
        readonly property real startX: Theme.size.switchInset + Theme.size.switchKnob / 2
        readonly property real shownRatio: pressed && dragging ? dragRatio : (control.checked ? 1 : 0)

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
