pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

T.Popup {
    id: panel

    readonly property PopupFollower follower: PopupFollower {
        target: panel
        dismissible: true
        pressOutside: PopupFollower.Closes
    }
    property bool keyboardOpened: false
    property bool openedWithoutKeyboard: false

    required property CommandState muteCommand
    property real volume: 1
    readonly property bool muted: muteCommand.checked
    readonly property real shown: track.dragging ? track.dragValue : volume

    signal volumeEdited(real value)

    function openWithoutKeyboard() {
        panel.openedWithoutKeyboard = true
        panel.open()
    }

    implicitWidth: Theme.size.volumePanel
    implicitHeight: implicitContentHeight + topPadding + bottomPadding
    topPadding: Theme.space.sm + Theme.space.xxs
    bottomPadding: Theme.space.sm
    horizontalPadding: 0
    focus: true
    modal: !panel.follower.passesInput
    dim: false
    closePolicy: T.Popup.CloseOnEscape
    onAboutToShow: {
        const opener = panel.parent as T.Control
        panel.keyboardOpened = !panel.openedWithoutKeyboard && opener !== null && opener.visualFocus
    }
    onClosed: panel.openedWithoutKeyboard = false
    onOpened: {
        if (panel.keyboardOpened) {
            track.forceActiveFocus(Qt.TabFocusReason)
            return
        }
        stay.restart()
    }

    background: PopupSurface {
        radius: Theme.radius.lg
    }

    HoverHandler {
        id: hover

        parent: panel.contentItem
        onHoveredChanged: {
            if (hovered)
                stay.stop()
            else
                stay.restart()
        }
    }

    Timer {
        id: stay

        objectName: "volumeStay"
        interval: Theme.motion.volumeStay
        onTriggered: {
            if (!hover.hovered && !track.dragging && !panel.keyboardOpened)
                panel.close()
        }
    }

    contentItem: Column {
        spacing: Theme.space.sm

        Button {
            objectName: "volumeClose"
            anchors.horizontalCenter: parent.horizontalCenter
            tiny: true
            tone: "ghost"
            iconName: "x"
            description: qsTr("Close")
            onClicked: panel.close()
        }

        Text {
            objectName: "volumeValue"
            anchors.horizontalCenter: parent.horizontalCenter
            textFormat: Text.PlainText
            text: panel.muted ? qsTr("Muted") : Math.round(panel.shown * 100) + "%"
            color: Theme.colors.textPrimary
            font: Theme.type.label.figures
        }

        Item {
            id: track

            property bool dragging: false
            property real dragValue: 0

            function valueAt(y: real): real {
                return Math.max(0, Math.min(1, 1 - y / height))
            }

            objectName: "volumeTrack"
            anchors.horizontalCenter: parent.horizontalCenter
            width: Theme.size.volumeKnob
            height: Theme.size.volumeTrack
            enabled: !panel.muted
            opacity: enabled ? 1 : Theme.disabledOpacity
            activeFocusOnTab: true
            Accessible.role: Accessible.Slider
            Accessible.name: qsTr("Volume")
            Keys.onUpPressed: panel.volumeEdited(Math.min(1, panel.volume + 0.05))
            Keys.onDownPressed: panel.volumeEdited(Math.max(0, panel.volume - 0.05))

            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                width: Theme.size.volumeRail
                height: parent.height
                radius: width / 2
                color: Theme.glass.well

                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: parent.height * panel.shown
                    radius: width / 2
                    color: Theme.colors.accent
                }
            }

            Rectangle {
                id: knob

                anchors.horizontalCenter: parent.horizontalCenter
                y: (1 - panel.shown) * track.height - height / 2
                width: Theme.size.volumeKnob
                height: width
                radius: width / 2
                color: Theme.colors.knob

                Shadows {
                    z: -1
                    anchors.fill: parent
                    radius: knob.radius
                    specs: Theme.glass.knobShadow
                }
            }

            FocusRing {
                anchors.fill: knob
                visible: track.activeFocus
                baseRadius: knob.radius
            }

            MouseArea {
                anchors.fill: parent
                anchors.margins: -Theme.space.xs
                onPressed: mouse => {
                    track.dragging = true
                    track.dragValue = track.valueAt(mouse.y - Theme.space.xs)
                    track.forceActiveFocus()
                }
                onPositionChanged: mouse => {
                    if (!track.dragging)
                        return
                    track.dragValue = track.valueAt(mouse.y - Theme.space.xs)
                    panel.volumeEdited(track.dragValue)
                }
                onReleased: {
                    panel.volumeEdited(track.dragValue)
                    track.dragging = false
                    if (!hover.hovered && !panel.keyboardOpened)
                        stay.restart()
                }
                onCanceled: track.dragging = false
            }
        }

        ToolbarButton {
            objectName: "volumeMute"
            anchors.horizontalCenter: parent.horizontalCenter
            iconName: panel.muted ? "vol" : "volx"
            text: panel.muteCommand.title
            selected: panel.muted
            enabled: panel.muteCommand.enabled
            onClicked: panel.muteCommand.trigger()
        }
    }
}
