pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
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

    readonly property real draggedValue: inner.valueAt(inner.position)
    readonly property real shownValue: control.pressed ? draggedValue : value
    property bool pressed: false
    readonly property real position: inner.position
    readonly property real visualPosition: inner.visualPosition
    readonly property real valueWidth: showValue ? Theme.space.md + Theme.size.sliderValue : 0
    readonly property real band: ticks.length > 0 ? Theme.size.sliderBand : height
    readonly property real leftPadding: inner.leftPadding
    readonly property real rightPadding: inner.rightPadding
    readonly property real availableWidth: inner.availableWidth
    readonly property Item handle: inner.handle
    readonly property bool visualFocus: control.activeFocus

    signal moved(real value)
    signal tickActivated(int index)

    implicitWidth: Theme.size.sliderWidth + valueWidth
    implicitHeight: ticks.length > 0 ? Theme.size.sliderTicked : Theme.size.control
    width: implicitWidth
    height: implicitHeight
    activeFocusOnTab: true
    opacity: enabled ? 1 : Theme.disabledOpacity

    Accessible.role: Accessible.Slider
    Accessible.description: valueText

    Accessible.onIncreaseAction: if (control.enabled) control.handleKey(Qt.Key_Right)
    Accessible.onDecreaseAction: if (control.enabled) control.handleKey(Qt.Key_Left)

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

    function handleKey(key: int): bool {
        const mapper = control.keyMapper
        const mapped = mapper !== null ? mapper(key) : undefined
        const next = mapped !== undefined ? mapped : control.keyedValue(key)
        if (next === undefined)
            return false
        control.moved(next)
        return true
    }

    Keys.onPressed: event => event.accepted = control.handleKey(event.key)

    TapHandler {
        onPressedChanged: {
            if (pressed)
                control.forceActiveFocus(Qt.MouseFocusReason)
        }
    }

    T.Slider {
        id: inner

        anchors.fill: parent
        activeFocusOnTab: false
        focusPolicy: Qt.NoFocus
        from: control.from
        to: control.to
        stepSize: control.stepSize
        live: false
        value: control.value
        containmentMask: control.ticks.length > 0 ? trackBand : null
        leftPadding: Theme.size.sliderHandlePressed / 2
        rightPadding: Theme.size.sliderHandlePressed / 2 + control.valueWidth
        topPadding: 0
        bottomPadding: 0

        Accessible.ignored: true

        onMoved: control.moved(control.draggedValue)
        onPressedChanged: {
            if (inner.pressed) {
                control.pressed = true
            } else {
                control.pressed = false
                inner.value = control.value
            }
        }

        background: Item {
            x: inner.leftPadding
            y: (control.band - height) / 2
            width: inner.availableWidth
            height: Theme.size.sliderTrack

            Rectangle {
                anchors.fill: parent
                radius: height / 2
                color: Theme.colors.strokeStrong
            }

            Rectangle {
                objectName: "fill"
                width: inner.visualPosition * parent.width
                height: parent.height
                radius: height / 2
                color: control.automatic ? Theme.colors.textDisabled : Theme.colors.accent
            }
        }

        handle: Item {
            x: inner.leftPadding + inner.visualPosition * inner.availableWidth
            y: control.band / 2
            z: 1

            Rectangle {
                id: knob

                objectName: "knob"
                anchors.centerIn: parent
                width: inner.pressed ? Theme.size.sliderHandlePressed : Theme.size.sliderHandle
                height: width
                radius: width / 2
                color: control.automatic ? Theme.colors.bgOverlay : Theme.colors.knob
                border.width: control.automatic ? Theme.size.focusRing : Theme.size.stroke
                border.color: control.automatic ? Theme.colors.textSecondary : Theme.colors.strokeStrong

                Behavior on width {
                    NumberAnimation {
                        duration: Theme.motion.fast
                        easing.type: Easing.BezierSpline
                        easing.bezierCurve: Theme.motion.standard
                    }
                }

                FocusRing {
                    visible: control.visualFocus
                    baseRadius: knob.width / 2
                }
            }

            Rectangle {
                objectName: "bubble"
                visible: inner.pressed && !control.showValue
                x: -width / 2
                y: -Theme.size.sliderHandlePressed / 2 - Theme.space.sm - height
                width: bubbleText.implicitWidth + 2 * Theme.space.sm
                height: Theme.size.sliderBubble
                radius: Theme.radius.sm
                color: Theme.colors.bgElevated
                border.width: Theme.size.stroke
                border.color: Theme.colors.strokeDefault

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
    }

    Item {
        id: trackBand

        width: control.width
        height: control.band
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

    Connections {
        target: control

        function onValueChanged() {
            if (!inner.pressed)
                inner.value = control.value
        }
    }
}
