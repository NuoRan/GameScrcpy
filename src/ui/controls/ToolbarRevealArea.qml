import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons

Item {
    id: area

    required property FloatingToolbar toolbar
    property bool active: true
    property int zoneTop: 0
    property int zoneHeight: Theme.size.toolbarReveal
    property int dwell: Theme.motion.toolbarDwell
    property int cooldown: Theme.motion.toolbarCooldown
    readonly property bool hoveringTop: zoneHover.hovered
    readonly property bool holding: presses.active
    readonly property bool cooling: cooldownTimer.running

    Binding {
        target: area.toolbar
        property: "blocked"
        value: area.holding || area.cooling
    }

    function insideGrip(p: point): bool {
        return grip.visible && p.x >= grip.x && p.x <= grip.x + grip.width
               && p.y >= grip.y && p.y <= grip.y + grip.height
    }

    Item {
        anchors.left: parent.left
        anchors.right: parent.right
        y: area.zoneTop
        height: area.zoneHeight

        HoverHandler {
            id: zoneHover

            property point last: Qt.point(-1, -1)

            enabled: area.active
            onHoveredChanged: {
                if (hovered)
                    return
                last = Qt.point(-1, -1)
                dwellTimer.stop()
            }
            onPointChanged: {
                const position = point.position
                if (!hovered || (position.x === last.x && position.y === last.y))
                    return
                last = position
                if (!area.holding && !area.cooling)
                    dwellTimer.restart()
            }
        }
    }

    Rectangle {
        objectName: "dwellLine"
        y: area.zoneTop
        width: area.width
        height: Theme.size.revealLine
        visible: area.active && zoneHover.hovered && !area.holding
        gradient: Gradient {
            orientation: Gradient.Horizontal

            GradientStop {
                position: 0
                color: Theme.colors.accentClear
            }
            GradientStop {
                position: 0.5
                color: Theme.glass.revealGlow
            }
            GradientStop {
                position: 1
                color: Theme.colors.accentClear
            }
        }
    }

    T.AbstractButton {
        id: grip

        objectName: "grip"
        anchors.horizontalCenter: parent.horizontalCenter
        y: area.zoneTop
        width: Theme.size.gripWidth
        height: Theme.size.gripHeight
        visible: area.active && !area.holding && !area.toolbar.shown
        hoverEnabled: true
        focusPolicy: Qt.NoFocus
        text: qsTr("Show the toolbar")
        Accessible.name: text
        onClicked: area.toolbar.reveal()

        background: Item {
            Shadows {
                anchors.fill: parent
                radius: Theme.radius.grip
                specs: Theme.glass.gripShadow
            }

            Item {
                anchors.fill: parent
                anchors.margins: -Theme.size.stroke
                anchors.topMargin: 0
                clip: true

                Rectangle {
                    anchors.fill: parent
                    anchors.topMargin: -Theme.radius.grip
                    radius: Theme.radius.grip + Theme.size.stroke
                    color: Theme.glass.gripEdge

                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: Theme.size.stroke
                        radius: Theme.radius.grip
                        color: Theme.glass.grip
                    }
                }
            }
        }

        contentItem: Item {
            Icon {
                anchors.centerIn: parent
                name: "cd"
                color: Theme.glass.onPictureText
            }
        }
    }

    PointHandler {
        id: presses

        acceptedButtons: Qt.AllButtons
        onActiveChanged: {
            if (active)
                dwellTimer.stop()
            else {
                if (!area.insideGrip(presses.point.position))
                    area.toolbar.conceal()
                cooldownTimer.restart()
            }
        }
    }

    Timer {
        id: dwellTimer

        interval: area.dwell
        onTriggered: {
            if (area.active && zoneHover.hovered && !area.holding && !area.cooling)
                area.toolbar.reveal()
        }
    }

    Timer {
        id: cooldownTimer

        interval: area.cooldown
    }
}
