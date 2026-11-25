pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme

Item {
    id: demo

    property string kind: ""
    property bool running: true

    readonly property bool live: demo.running && !Theme.reducedMotion
    readonly property string family: {
        switch (demo.kind) {
        case "hold":
        case "longPress":
        case "turbo":
        case "multiPress":
        case "tap":
            return "press"
        case "swipe":
        case "rightWalk":
            return "move"
        case "wasd":
        case "padStick":
            return "stick"
        case "dial":
        case "actionWheel":
            return "wheel"
        case "camera":
        case "padCamera":
        case "freeLook":
        case "tempCursor":
        case "skill":
            return "look"
        case "pinch":
            return "pinch"
        default:
            return "press"
        }
    }
    readonly property bool holds: demo.kind === "hold" || demo.kind === "longPress"
    readonly property real hotX: stage.width * 0.64
    readonly property real midY: stage.height / 2

    implicitHeight: Theme.size.infoDemo
    clip: true

    Rectangle {
        anchors.fill: parent
        radius: Theme.radius.md
        color: Theme.colors.bgSunken
        border.width: Theme.size.stroke
        border.color: Theme.colors.strokeSubtle
    }

    Item {
        id: stage

        anchors.fill: parent
        anchors.margins: Theme.space.sm

        Rectangle {
            visible: demo.family === "stick" || demo.family === "wheel"
            anchors.centerIn: parent
            width: Math.min(parent.width, parent.height) * 0.62
            height: width
            radius: width / 2
            color: "transparent"
            border.width: Theme.size.stroke
            border.color: Theme.colors.strokeStrong
        }

        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            x: stage.width * 0.22
            width: stage.width * 0.4
            height: Theme.size.stroke
            radius: Theme.size.stroke / 2
            visible: demo.family === "move"
            color: Theme.colors.accentLine
        }

        Item {
            id: aim

            visible: demo.family === "look"
            anchors.centerIn: parent
            width: Math.min(parent.width, parent.height) * 0.46
            height: width

            Rectangle {
                anchors.centerIn: parent
                width: Theme.size.previewDot
                height: width
                radius: width / 2
                color: Theme.colors.textSecondary
            }

            Rectangle {
                id: needle

                x: parent.width / 2 - width / 2
                y: parent.height / 2 - height
                width: Theme.size.stroke * 2
                height: parent.height * 0.4
                radius: width / 2
                color: Theme.colors.accent
                transformOrigin: Item.Bottom
            }
        }

        Rectangle {
            id: wheelNeedle

            readonly property real most: Math.min(stage.width, stage.height) * 0.27

            visible: demo.family === "wheel"
            x: (stage.width - stage.most) / 2
            y: stage.height / 2 - height
            width: Theme.size.stroke * 2
            height: stage.most
            radius: width / 2
            color: Theme.colors.accent
            transformOrigin: Item.Bottom
        }

        Rectangle {
            id: finger

            width: Theme.size.previewDot * 1.6
            height: width
            radius: width / 2
            color: Theme.colors.textPrimary
            x: demo.hotX - width / 2
            y: demo.midY - height / 2

            Rectangle {
                anchors.centerIn: parent
                width: parent.width * 2
                height: width
                radius: width / 2
                color: Theme.colors.accentHalo
                z: -1
            }
        }

        Rectangle {
            id: other

            visible: demo.family === "pinch" || demo.kind === "multiPress"
            width: finger.width
            height: width
            radius: width / 2
            color: Theme.colors.textPrimary
            x: demo.hotX - width / 2
            y: demo.midY - height / 2
        }
    }

    onFamilyChanged: demo.restart()
    onLiveChanged: demo.restart()

    function restart() {
        pose()
        cycle.restart()
    }

    function pose() {
        finger.scale = 1
        finger.x = demo.family === "move" ? stage.width * 0.22 - finger.width / 2 : demo.hotX - finger.width / 2
        finger.y = demo.family === "move" ? stage.height * 0.72 - finger.height / 2 : demo.midY - finger.height / 2
        other.scale = 1
        other.x = demo.hotX - other.width / 2
        other.y = demo.midY - other.height / 2
        needle.rotation = 0
        wheelNeedle.rotation = 0
    }

    SequentialAnimation {
        id: cycle

        running: demo.live
        loops: Animation.Infinite

        PauseAnimation { duration: Theme.motion.demoWait }
        ScriptAction { script: demo.pose() }

        ParallelAnimation {
            PropertyAnimation {
                target: finger
                property: "scale"
                to: demo.family === "press" && !demo.holds ? 0.45 : 1
                duration: Theme.motion.demoPress
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
            PropertyAnimation {
                target: finger
                property: "x"
                to: demo.family === "stick" ? demo.hotX + stage.width * 0.14 - finger.width / 2
                    : demo.family === "move" ? stage.width * 0.78 - finger.width / 2
                    : demo.hotX - finger.width / 2
                duration: Theme.motion.demoTravel
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
            PropertyAnimation {
                target: finger
                property: "y"
                to: demo.family === "stick" ? stage.height * 0.28 - finger.height / 2
                    : demo.family === "move" ? stage.height * 0.3 - finger.height / 2
                    : demo.midY - finger.height / 2
                duration: Theme.motion.demoTravel
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
            PropertyAnimation {
                target: other
                property: "scale"
                to: 0.45
                duration: Theme.motion.demoPress
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
            PropertyAnimation {
                target: other
                property: "x"
                to: demo.family === "pinch" ? demo.hotX + stage.width * 0.12 : demo.hotX - other.width / 2
                duration: Theme.motion.demoTravel
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
            PropertyAnimation {
                target: needle
                property: "rotation"
                to: demo.family === "look" ? 26 : 0
                duration: Theme.motion.demoTravel
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
            PropertyAnimation {
                target: wheelNeedle
                property: "rotation"
                to: demo.family === "wheel" ? 55 : 0
                duration: Theme.motion.demoTravel
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
        }

        PauseAnimation {
            duration: demo.kind === "turbo" ? Theme.motion.demoBurst
                    : demo.holds ? Theme.motion.demoTravel
                    : Theme.motion.demoHold
        }

        ParallelAnimation {
            PropertyAnimation {
                target: finger
                property: "scale"
                to: 1
                duration: Theme.motion.demoPress
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.exit
            }
            PropertyAnimation {
                target: finger
                property: "x"
                to: demo.family === "move" ? stage.width * 0.22 - finger.width / 2 : demo.hotX - finger.width / 2
                duration: Theme.motion.demoTravel
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
            PropertyAnimation {
                target: finger
                property: "y"
                to: demo.family === "move" ? stage.height * 0.72 - finger.height / 2 : demo.midY - finger.height / 2
                duration: Theme.motion.demoTravel
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
            PropertyAnimation {
                target: other
                property: "scale"
                to: 1
                duration: Theme.motion.demoPress
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.exit
            }
            PropertyAnimation {
                target: other
                property: "x"
                to: demo.hotX - other.width / 2
                duration: Theme.motion.demoTravel
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
            PropertyAnimation {
                target: needle
                property: "rotation"
                to: demo.family === "look" ? -26 : 0
                duration: Theme.motion.demoTravel
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
            PropertyAnimation {
                target: wheelNeedle
                property: "rotation"
                to: demo.family === "wheel" ? -55 : 0
                duration: Theme.motion.demoTravel
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
        }
    }
}