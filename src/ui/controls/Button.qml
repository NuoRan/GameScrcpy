pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons

T.Button {
    id: control

    property string iconName
    property string tone: "secondary"
    property bool small: false
    property string description
    property string joined
    property string toolTip
    property string shortcut
    readonly property bool raised: tone === "primary" || tone === "secondary" || tone === "danger"

    readonly property color foreground: {
        switch (tone) {
        case "primary":
            return Theme.colors.accentText
        case "danger":
            return Theme.colors.dangerText
        case "ghost":
            return hovered && enabled ? Theme.colors.textPrimary : Theme.colors.textSecondary
        default:
            return Theme.colors.textPrimary
        }
    }

    implicitHeight: small ? Theme.size.controlSmall : Theme.size.control
    implicitWidth: text === "" ? implicitHeight : implicitContentWidth + leftPadding + rightPadding
    horizontalPadding: text === "" ? 0 : small ? Theme.space.md - Theme.space.xxs : Theme.space.md + Theme.space.xxs
    verticalPadding: 0
    spacing: small ? Theme.space.xs + Theme.space.xxs : Theme.space.sm
    hoverEnabled: true
    opacity: enabled ? 1 : Theme.disabledOpacity
    font.pixelSize: small ? Theme.type.caption.size : Theme.type.label.size
    font.weight: tone === "primary" ? Font.DemiBold : Font.Medium
    scale: down ? Theme.motion.pressScale : 1

    Behavior on scale {
        enabled: !Theme.reducedMotion

        SpringAnimation {
            spring: Theme.motion.springStrength
            damping: Theme.motion.springDamping
        }
    }

    Accessible.name: text !== "" ? text : description !== "" ? description : toolTip

    Tooltip {
        objectName: "toolTip"
        text: control.toolTip
        shortcut: control.shortcut
        wanted: control.toolTip !== "" && control.hovered && !control.down
    }

    contentItem: Item {
        implicitWidth: row.implicitWidth
        implicitHeight: row.implicitHeight

        Row {
            id: row
            anchors.centerIn: parent
            spacing: control.spacing

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                visible: control.iconName !== ""
                name: control.iconName
                size: control.text === "" && !control.small ? Theme.size.icon : Theme.size.iconSmall
                color: control.foreground
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: control.text !== ""
                textFormat: Text.PlainText
                text: control.text
                font: control.font
                color: control.foreground
            }
        }
    }

    background: Rectangle {
        id: face

        implicitWidth: control.implicitHeight
        implicitHeight: control.implicitHeight
        radius: Theme.radius.md
        topLeftRadius: control.joined === "end" ? 0 : radius
        bottomLeftRadius: control.joined === "end" ? 0 : radius
        topRightRadius: control.joined === "start" ? 0 : radius
        bottomRightRadius: control.joined === "start" ? 0 : radius
        color: {
            switch (control.tone) {
            case "ghost":
                return "transparent"
            case "primary":
                return control.hovered && control.enabled ? Theme.glass.primaryHover : Theme.glass.primary
            default:
                return control.hovered && control.enabled ? Theme.glass.controlHover : Theme.glass.control
            }
        }
        border.width: control.raised && Theme.glass.controlEdge.a > 0 ? Theme.size.stroke : 0
        border.color: Theme.glass.controlEdge

        Behavior on color {
            ColorAnimation {
                duration: Theme.motion.fast
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
        }

        Loader {
            z: -1
            anchors.fill: parent
            active: control.enabled && control.tone === "primary"
            sourceComponent: SoftShadow {
                radius: face.radius
                color: Theme.glass.primaryFar.color
                blur: Theme.glass.primaryFar.blur
                spread: Theme.glass.primaryFar.spread
                offset: Theme.glass.primaryFar.offset
            }
        }

        Loader {
            z: -1
            anchors.fill: parent
            active: control.raised && Theme.glass.controlNear.color.a > 0
            sourceComponent: SoftShadow {
                radius: face.radius
                color: Theme.glass.controlNear.color
                blur: Theme.glass.controlNear.blur
                offset: Theme.glass.controlNear.offset
            }
        }

        Loader {
            anchors.fill: parent
            active: control.raised && Theme.glass.glintControl.a > 0
            sourceComponent: Glint {
                radius: face.topLeftRadius
                reach: Theme.size.glintControlReach
                depth: Theme.size.glintControlDepth
                color: Theme.glass.glintControl
            }
        }

        StateLayer {
            anchors.fill: parent
            radius: face.radius
            topLeftRadius: face.topLeftRadius
            bottomLeftRadius: face.bottomLeftRadius
            topRightRadius: face.topRightRadius
            bottomRightRadius: face.bottomRightRadius
            hovered: control.hovered && control.tone === "ghost"
            pressed: control.down
        }

        FocusRing {
            visible: control.visualFocus
            baseRadius: face.radius
        }
    }
}
