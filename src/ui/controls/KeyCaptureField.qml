pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons

T.Control {
    id: control

    property var keys: []
    property string placeholderText: qsTr("Click, then press a key")
    property string conflictText
    property string changeText: qsTr("Change")
    property bool clearable: true
    property bool showCapturing: false
    readonly property bool capturing: internal.capturing
    readonly property bool shownCapturing: internal.capturing || showCapturing
    readonly property bool bound: keys.length > 0

    signal keyCaptured(int key, int nativeScanCode, int modifiers)
    signal mouseCaptured(int button, int modifiers)
    signal wheelCaptured(int dx, int dy, int modifiers)
    signal cleared()

    function begin() {
        internal.pendingKey = 0
        internal.capturing = true
        if (!activeFocus)
            forceActiveFocus(Qt.OtherFocusReason)
    }

    function cancel() {
        internal.capturing = false
        internal.pendingKey = 0
    }

    implicitWidth: control.shownCapturing ? Theme.size.keyCaptureWidth : idle.implicitWidth
    implicitHeight: control.shownCapturing ? Theme.size.field : idle.implicitHeight
    padding: 0
    focusPolicy: Qt.StrongFocus
    hoverEnabled: true
    opacity: enabled ? 1 : Theme.disabledOpacity

    Accessible.role: Accessible.Button
    Accessible.name: control.shownCapturing ? waiting.text
                     : control.bound ? control.keys.map(key => key.text).join(" + ") : control.placeholderText
    Accessible.description: control.conflictText

    onActiveFocusChanged: {
        if (!activeFocus)
            cancel()
    }

    Keys.onShortcutOverride: event => event.accepted = internal.capturing || internal.clears(event)
    Keys.onPressed: event => {
        if (!internal.capturing) {
            if (event.key === Qt.Key_Space || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                event.accepted = true
                control.begin()
            } else if (internal.clears(event)) {
                event.accepted = true
                control.cleared()
            }
            return
        }
        event.accepted = true
        if (event.isAutoRepeat)
            return
        if (internal.isModifier(event.key)) {
            internal.pendingKey = event.key
            internal.pendingScanCode = event.nativeScanCode
            return
        }
        const key = event.key
        const scanCode = event.nativeScanCode
        const modifiers = event.modifiers
        control.cancel()
        control.keyCaptured(key, scanCode, modifiers)
    }
    Keys.onReleased: event => {
        if (!internal.capturing)
            return
        event.accepted = true
        if (event.isAutoRepeat || internal.pendingKey === 0 || event.key !== internal.pendingKey)
            return
        const key = internal.pendingKey
        const scanCode = internal.pendingScanCode
        control.cancel()
        control.keyCaptured(key, scanCode, Qt.NoModifier)
    }

    QtObject {
        id: internal

        property bool capturing: false
        property int pendingKey: 0
        property int pendingScanCode: 0

        function isModifier(key: int): bool {
            return key === Qt.Key_Control || key === Qt.Key_Shift || key === Qt.Key_Alt || key === Qt.Key_Meta
        }

        function clears(event: KeyEvent): bool {
            return control.clearable && control.bound && event.modifiers === Qt.NoModifier
                   && (event.key === Qt.Key_Delete || event.key === Qt.Key_Backspace)
        }
    }

    background: FieldFrame {
        visible: control.shownCapturing
        focused: true
    }

    HoverHandler {
        id: hover
    }

    Item {
        id: face

        objectName: "keyCaptureFace"
        anchors.fill: parent

        MouseArea {
            id: area

            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            hoverEnabled: true
            preventStealing: true
            cursorShape: Qt.PointingHandCursor

            onPressed: mouse => {
                if (!control.capturing) {
                    if (mouse.button !== Qt.LeftButton) {
                        mouse.accepted = false
                        return
                    }
                    control.begin()
                    return
                }
                const button = mouse.button
                const modifiers = mouse.modifiers
                control.cancel()
                control.mouseCaptured(button, modifiers)
            }
            onWheel: wheel => {
                if (!control.capturing || (wheel.angleDelta.x === 0 && wheel.angleDelta.y === 0)) {
                    wheel.accepted = control.capturing
                    return
                }
                const dx = wheel.angleDelta.x
                const dy = wheel.angleDelta.y
                const modifiers = wheel.modifiers
                control.cancel()
                control.wheelCaptured(dx, dy, modifiers)
            }
        }

        Row {
            id: idle

            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            visible: !control.shownCapturing
            spacing: Theme.space.sm

            Chip {
                objectName: "keyConflict"
                anchors.verticalCenter: parent.verticalCenter
                visible: control.conflictText !== ""
                tone: "warn"
                iconName: "alert"
                text: control.conflictText
            }

            Row {
                id: caps

                objectName: "keyCaps"
                anchors.verticalCenter: parent.verticalCenter
                visible: control.bound
                spacing: Theme.size.kbdRowGap

                Repeater {
                    model: control.keys

                    delegate: Keycap {
                        required property var modelData

                        text: modelData.text
                        iconName: modelData.mouse === true && modelData.text === "" ? "mouse" : ""
                    }
                }
            }

            Text {
                objectName: "keyPlaceholder"
                anchors.verticalCenter: parent.verticalCenter
                visible: !control.bound
                textFormat: Text.PlainText
                text: control.placeholderText
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }

            Button {
                objectName: "keyCaptureChange"
                anchors.verticalCenter: parent.verticalCenter
                tone: "ghost"
                tiny: true
                text: control.changeText
                focusPolicy: Qt.NoFocus
                onClicked: control.begin()
            }

            T.AbstractButton {
                id: remove

                objectName: "keyRemove"
                anchors.verticalCenter: parent.verticalCenter
                visible: control.bound && control.clearable
                opacity: hover.hovered || control.activeFocus ? 1 : 0
                hoverEnabled: true
                focusPolicy: Qt.NoFocus
                implicitWidth: Theme.size.buttonTiny
                implicitHeight: Theme.size.buttonTiny
                text: qsTr("Remove the key")
                Accessible.name: text
                Accessible.ignored: !hover.hovered && !control.activeFocus
                onClicked: control.cleared()

                contentItem: Item {
                    Icon {
                        anchors.centerIn: parent
                        name: "x"
                        size: Theme.size.iconSmall
                        color: remove.hovered ? Theme.colors.textPrimary : Theme.colors.textTertiary
                    }
                }

                background: Rectangle {
                    radius: Theme.radius.sm
                    color: remove.hovered ? Theme.colors.stateHover : "transparent"
                }
            }
        }

        Row {
            visible: control.shownCapturing
            x: Theme.size.fieldPadding
            width: parent.width - x - end.width - Theme.size.fieldPadding
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.xs + Theme.space.xxs

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.size.railDot
                height: width
                radius: width / 2
                color: Theme.colors.accent
            }

            Text {
                id: waiting

                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - Theme.size.railDot - parent.spacing
                textFormat: Text.PlainText
                text: qsTr("Press the new shortcut…")
                elide: Text.ElideRight
                color: Theme.colors.textPrimary
                font: Theme.type.text13.font
            }
        }

        T.AbstractButton {
            id: end

            objectName: "keyCaptureEnd"
            anchors.right: parent.right
            anchors.rightMargin: Theme.size.fieldPadding
            anchors.verticalCenter: parent.verticalCenter
            visible: control.shownCapturing
            hoverEnabled: true
            focusPolicy: Qt.NoFocus
            implicitWidth: stop.implicitWidth
            implicitHeight: Theme.size.buttonTiny
            text: qsTr("Stop waiting")
            Accessible.name: text
            onClicked: control.cancel()

            contentItem: Item {
                Text {
                    id: stop

                    anchors.centerIn: parent
                    textFormat: Text.PlainText
                    text: qsTr("Cancel")
                    color: end.hovered ? Theme.colors.textSecondary : Theme.colors.textTertiary
                    font: Theme.type.cap.font
                }
            }

            background: Item {}
        }
    }
}
