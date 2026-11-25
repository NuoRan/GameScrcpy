pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme

Item {
    id: control

    property real value: 0
    property real from: 0
    property real to: 1
    property real stepSize: 0
    property bool showValue: true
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
    readonly property real valueWidth: showValue ? Theme.space.md + Theme.size.sliderValue : 0
    readonly property real band: ticks.length > 0 ? Theme.size.sliderBand : height
    readonly property real leftPadding: Theme.size.sliderHandlePressed / 2
    readonly property real rightPadding: Theme.size.sliderHandlePressed / 2 + valueWidth
    readonly property real availableWidth: Math.max(0, width - leftPadding - rightPadding)
    readonly property Item handle: knob
    readonly property bool visualFocus: control.activeFocus && !control.focusedByPointer

    signal moved(real value)
    signal valueEdited(real value)
    signal tickActivated(int index)

    implicitWidth: Theme.size.sliderWidth + valueWidth
    implicitHeight: ticks.length > 0 ? Theme.size.sliderTicked : Theme.size.control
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
        color: Theme.colors.strokeStrong
    }

    Rectangle {
        objectName: "fill"
        x: control.leftPadding
        y: (control.band - height) / 2
        width: control.position * control.availableWidth
        height: Theme.size.sliderTrack
        radius: height / 2
        color: control.automatic ? Theme.colors.textDisabled : Theme.colors.accent
    }

    Item {
        id: knob

        x: control.leftPadding + control.position * control.availableWidth - width / 2
        y: control.band / 2 - height / 2
        width: control.pressed ? Theme.size.sliderHandlePressed : Theme.size.sliderHandle
        height: width
        scale: pointer.containsMouse && !control.pressed ? Theme.motion.hoverScale : 1

        Behavior on scale {
            NumberAnimation {
                duration: Theme.motion.fast
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
        }

        Rectangle {
            objectName: "knob"
            anchors.fill: parent
            radius: width / 2
            color: control.automatic ? Theme.glass.thick : Theme.colors.knob
            border.width: control.automatic ? Theme.size.focusRing : Theme.size.stroke
            border.color: control.automatic ? Theme.colors.textSecondary : Theme.colors.strokeStrong

            Behavior on color {
                ColorAnimation {
                    duration: Theme.motion.fast
                    easing.type: Easing.BezierSpline
                    easing.bezierCurve: Theme.motion.standard
                }
            }

            FocusRing {
                visible: control.visualFocus
                baseRadius: width / 2
            }
        }

        Rectangle {
            id: bubble

            objectName: "bubble"
            visible: control.pressed && !control.showValue
            x: (parent.width - width) / 2
            y: -Theme.space.sm - height
            width: bubbleText.implicitWidth + 2 * Theme.space.sm
            height: Theme.size.sliderBubble
            radius: Theme.radius.sm
            color: Theme.glass.thick

            SoftShadow {
                z: -1
                anchors.fill: parent
                radius: bubble.radius
                color: Theme.glass.floatNear.color
                blur: Theme.glass.floatNear.blur
                spread: Theme.glass.floatNear.spread
                offset: Theme.glass.floatNear.offset
            }

            Text {
                id: bubbleText

                anchors.centerIn: parent
                textFormat: Text.PlainText
                text: control.valueText
                color: Theme.colors.textPrimary
                font.family: Theme.type.monoFamily
                font.pixelSize: Theme.type.caption.size
            }
        }
    }

    Repeater {
        model: control.ticks

        delegate: Item {
            id: tick

            required property var modelData
            required property int index
            readonly property bool first: modelData.position <= 0
            readonly property bool last: modelData.position >= 1

            x: control.leftPadding + tick.modelData.position * control.availableWidth
            y: control.band / 2

            Rectangle {
                x: -width / 2
                width: Theme.size.stroke
                height: Theme.size.sliderTick
                color: Theme.colors.strokeStrong
            }

            Text {
                objectName: "tick"
                x: tick.first ? 0 : tick.last ? -width : -width / 2
                y: Theme.size.sliderTick + Theme.space.xxs
                textFormat: Text.PlainText
                text: tick.modelData.text
                color: tick.modelData.current ? Theme.colors.textPrimary : Theme.colors.textTertiary
                font.pixelSize: Theme.type.micro.size
                font.weight: tick.modelData.current ? Font.DemiBold : Font.Normal

                MouseArea {
                    anchors.fill: parent
                    enabled: control.enabled
                    cursorShape: Qt.PointingHandCursor
                    onClicked: control.tickActivated(tick.index)
                }
            }
        }
    }

    Text {
        visible: control.showValue
        x: control.width - width
        width: Theme.size.sliderValue
        height: control.band
        textFormat: Text.PlainText
        text: control.valueText
        color: Theme.colors.textSecondary
        font.family: Theme.type.monoFamily
        font.pixelSize: Theme.type.mono.size
        horizontalAlignment: Text.AlignRight
        verticalAlignment: Text.AlignVCenter
    }

    MouseArea {
        id: pointer

        x: 0
        y: 0
        width: control.leftPadding + control.availableWidth + control.leftPadding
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
            control.draft = control.positionAt(mouse.x)
            control.startValue = control.value
            control.reported = control.value
            control.dragged = false
            control.pressed = true
        }
        onPositionChanged: mouse => {
            if (!control.pressed)
                return
            const next = control.positionAt(mouse.x)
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