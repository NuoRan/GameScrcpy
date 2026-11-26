pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme

Item {
    id: control

    property real value: 0
    property real from: 0
    property real to: 1
    property real stepSize: 0
    property bool showValue: false
    property string valueText: Math.round(control.shownValue).toString()
    property bool automatic: false
    property var ticks: []
    property var keyMapper: null
    property bool pressed: false
    property real draft: 0
    property real reported: 0
    property real startValue: 0
    property bool dragged: false
    property bool focusedByPointer: false
    focusPolicy: Qt.StrongFocus

    readonly property real ratio: to === from ? 0 : Math.max(0, Math.min(1, (value - from) / (to - from)))
    readonly property real position: control.pressed ? control.draft : ratio
    readonly property real draggedPosition: position
    readonly property real draggedValue: control.valueAt(position)
    readonly property real shownValue: control.pressed ? draggedValue : value
    readonly property real visualPosition: position
    readonly property real valueWidth: showValue ? Theme.space.md + valueLabel.implicitWidth : 0
    readonly property real band: Theme.size.slider
    readonly property real leftPadding: 0
    readonly property real rightPadding: valueWidth
    readonly property real availableWidth: Math.max(0, width - leftPadding - rightPadding)
    readonly property Item handle: knob
    readonly property bool visualFocus: control.activeFocus && !control.focusedByPointer

    signal moved(real value)
    signal valueEdited(real value)
    signal tickActivated(int index)

    implicitWidth: Theme.size.sliderMinimum + valueWidth
    implicitHeight: ticks.length > 0 ? Theme.size.slider + Theme.space.md + Theme.space.xxs : Theme.size.slider
    width: implicitWidth
    height: implicitHeight
    opacity: enabled ? 1 : Theme.disabledOpacity
    onActiveFocusChanged: {
        if (!activeFocus)
            control.focusedByPointer = false
    }

    Accessible.role: Accessible.Slider
    Accessible.description: valueText

    Accessible.onIncreaseAction: if (control.enabled) control.step(Qt.Key_Right)
    Accessible.onDecreaseAction: if (control.enabled) control.step(Qt.Key_Left)

    function valueAt(position: real): real {
        const raw = from + (to - from) * Math.max(0, Math.min(1, position))
        if (stepSize === 0)
            return Math.max(from, Math.min(to, raw))
        return Math.max(from, Math.min(to, from + Math.round((raw - from) / stepSize) * stepSize))
    }

    function positionAt(x: real): real {
        return availableWidth === 0 ? 0 : Math.max(0, Math.min(1, (x - leftPadding) / availableWidth))
    }

    function stepped(direction: int): real {
        const step = stepSize !== 0 ? stepSize : 0.1
        return Math.max(from, Math.min(to, value + direction * step))
    }

    function keyedValue(key: int): var {
        switch (key) {
        case Qt.Key_Left:
        case Qt.Key_Down:
            return control.stepped(-1)
        case Qt.Key_Right:
        case Qt.Key_Up:
            return control.stepped(1)
        case Qt.Key_PageUp:
            return Math.min(to, value + (to - from) / 10)
        case Qt.Key_PageDown:
            return Math.max(from, value - (to - from) / 10)
        case Qt.Key_Home:
            return from
        case Qt.Key_End:
            return to
        }
        return undefined
    }

    function step(key: int): bool {
        const mapper = control.keyMapper
        if (mapper !== null && mapper(key) !== undefined)
            return true
        const next = control.keyedValue(key)
        if (next === undefined)
            return false
        if (next === control.value)
            return true
        control.moved(next)
        control.valueEdited(next)
        return true
    }

    Keys.onPressed: event => event.accepted = control.step(event.key)

    Rectangle {
        x: control.leftPadding
        y: (control.band - height) / 2
        width: control.availableWidth
        height: Theme.size.sliderTrack
        radius: height / 2
        color: Theme.glass.well
        border.width: Theme.size.stroke
        border.color: Theme.glass.wellStroke
    }

    Rectangle {
        objectName: "fill"
        x: control.leftPadding
        y: (control.band - height) / 2
        width: control.position * control.availableWidth
        height: Theme.size.sliderTrack
        radius: height / 2
        color: control.automatic ? Theme.colors.textDisabled : Theme.colors.accent
        gradient: control.automatic ? null : fillGradient

        Gradient {
            id: fillGradient

            orientation: Gradient.Horizontal

            GradientStop {
                position: 0
                color: Theme.alpha(Theme.colors.accent, 0.7)
            }
            GradientStop {
                position: 1
                color: Theme.colors.accent
            }
        }
    }

    Item {
        id: knob

        x: control.leftPadding + control.position * control.availableWidth - width / 2
        y: control.band / 2 - height / 2
        width: Theme.size.sliderKnob
        height: width

        Shadows {
            anchors.fill: parent
            radius: width / 2
            specs: Theme.glass.knobShadow
        }

        Rectangle {
            objectName: "knob"
            anchors.fill: parent
            radius: width / 2
            color: Theme.colors.knob
            border.width: Theme.size.stroke
            border.color: Theme.glass.knobEdge

            FocusRing {
                visible: control.visualFocus
                baseRadius: width / 2
            }
        }
    }

    Repeater {
        model: control.ticks

        delegate: Text {
            id: tick

            required property var modelData
            required property int index

            objectName: "tick"
            x: control.leftPadding + tick.modelData.position * control.availableWidth - width / 2
            y: Theme.size.slider - Theme.space.xs
            textFormat: Text.PlainText
            text: tick.modelData.text
            color: tick.modelData.current ? Theme.colors.textPrimary : Theme.colors.textTertiary
            font: tick.modelData.current ? Theme.type.markStrong.font : Theme.type.mark.font

            MouseArea {
                anchors.fill: parent
                enabled: control.enabled
                cursorShape: Qt.PointingHandCursor
                onClicked: control.tickActivated(tick.index)
            }
        }
    }

    Text {
        id: valueLabel

        visible: control.showValue
        x: control.width - width
        height: control.band
        textFormat: Text.PlainText
        text: control.valueText
        color: Theme.colors.textSecondary
        font: Theme.type.text13.figures
        horizontalAlignment: Text.AlignRight
        verticalAlignment: Text.AlignVCenter
    }

    MouseArea {
        id: pointer

        x: -Theme.size.sliderKnob / 2
        y: 0
        width: control.availableWidth + Theme.size.sliderKnob
        height: control.band
        enabled: control.enabled
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton
        cursorShape: Qt.PointingHandCursor

        onPressed: mouse => {
            if ((control.focusPolicy & Qt.ClickFocus) === Qt.ClickFocus) {
                control.focusedByPointer = true
                control.forceActiveFocus(Qt.MouseFocusReason)
            }
            control.draft = control.positionAt(mouse.x + pointer.x)
            control.startValue = control.value
            control.reported = control.value
            control.dragged = false
            control.pressed = true
        }
        onPositionChanged: mouse => {
            if (!control.pressed)
                return
            const next = control.positionAt(mouse.x + pointer.x)
            if (next === control.draft)
                return
            control.draft = next
            const shown = control.valueAt(next)
            if (shown === control.reported)
                return
            control.reported = shown
            control.dragged = true
            control.moved(shown)
        }
        onReleased: {
            const wanted = control.valueAt(control.draft)
            if (control.dragged || wanted !== control.startValue) {
                if (wanted !== control.reported)
                    control.moved(wanted)
                control.valueEdited(wanted)
            }
            control.pressed = false
        }
        onCanceled: {
            if (control.reported !== control.startValue)
                control.moved(control.startValue)
            control.pressed = false
        }
    }
}
