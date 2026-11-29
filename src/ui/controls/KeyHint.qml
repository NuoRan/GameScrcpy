pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import GameScrcpy.Theme
import GameScrcpy.Icons

Item {
    id: hint

    property string text
    property string iconName
    property string tagIcon
    property string type
    property string shape
    property bool tiny: false
    property bool small: false
    property bool large: false
    property bool square: false
    property bool selected: false
    property bool conflict: false
    property bool frosted: true
    property color ink: Theme.colors.accent
    property color edge: Theme.colors.keyHintStroke
    property string mouseButton

    readonly property string form: {
        if (hint.square)
            return "direction"
        if (hint.shape !== "" && hint.shape !== "key")
            return hint.shape
        switch (hint.type) {
        case "hold":
        case "multiPress":
        case "freeLook":
        case "tempCursor":
            return "hold"
        case "longPress":
            return "timed"
        case "turbo":
            return "turbo"
        case "swipe":
            return "drag"
        case "skill":
            return "aim"
        }
        return "tap"
    }
    readonly property string shownIcon: hint.iconName !== "" ? hint.iconName : hint.mouseButton !== "" ? "mouse" : ""
    readonly property real side: hint.large ? Theme.size.keyCapLarge : hint.small ? Theme.size.keyCapSmall
                                 : hint.tiny ? Theme.size.keyCapTiny : Theme.size.keyCap
    readonly property real corner: hint.form !== "direction" ? hint.side / 2
                                   : hint.tiny ? Theme.size.keyCapSquareRadius / 2 : Theme.size.keyCapSquareRadius
    readonly property real inset: hint.tiny ? 2 * Theme.size.stroke : Theme.space.xxs + Theme.size.stroke
    readonly property bool labelled: !hint.tiny && (hint.text !== "" || hint.shownIcon !== "")

    implicitWidth: Math.max(hint.form === "drag" ? hint.side + hint.side / 2 : hint.side,
                            hint.labelled ? content.implicitWidth + 2 * Theme.space.xs : 0)
    implicitHeight: side

    Accessible.role: Accessible.StaticText
    Accessible.name: text

    Shadows {
        anchors.fill: parent
        visible: !hint.tiny
        radius: hint.corner
        specs: Theme.glass.keyCapShadow
    }

    Loader {
        anchors.fill: parent
        active: hint.frosted && !hint.tiny
        sourceComponent: Frosted {
            anchors.fill: parent
            radius: hint.corner
            blur: Theme.glass.hintBlur
            saturation: 1
        }
    }

    Rectangle {
        objectName: "face"
        anchors.fill: parent
        radius: hint.corner
        color: Theme.colors.keyHintFill
    }

    Rectangle {
        objectName: "edge"
        anchors.fill: parent
        anchors.margins: hint.selected ? -Theme.size.focusRing : -Theme.size.stroke
        visible: hint.selected || hint.form !== "turbo"
        radius: hint.corner - anchors.margins
        color: "transparent"
        border.width: hint.selected ? Theme.size.focusRing : Theme.size.stroke
        border.color: hint.selected ? hint.ink : hint.edge
    }

    Shape {
        objectName: "turboEdge"
        anchors.fill: parent
        visible: hint.form === "turbo" && !hint.selected
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            fillColor: "transparent"
            strokeColor: Theme.colors.keyHintText
            strokeWidth: Theme.size.selectRing
            strokeStyle: ShapePath.DashLine
            dashPattern: Theme.size.camZoneDash

            PathRectangle {
                x: 0
                y: 0
                width: hint.width
                height: hint.height
                radius: hint.corner
            }
        }
    }

    Rectangle {
        objectName: "holdRing"
        anchors.fill: parent
        anchors.margins: hint.inset
        visible: hint.form === "hold"
        radius: Math.max(0, hint.corner - hint.inset)
        color: "transparent"
        border.width: Theme.size.selectRing
        border.color: Theme.colors.keyHintRing
    }

    Shape {
        objectName: "timedArc"
        anchors.fill: parent
        visible: hint.form === "timed"
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            fillColor: "transparent"
            strokeColor: Theme.colors.keyHintText
            strokeWidth: Theme.size.selectRing
            capStyle: ShapePath.RoundCap

            PathAngleArc {
                centerX: hint.width / 2
                centerY: hint.height / 2
                radiusX: hint.width / 2 - hint.inset
                radiusY: hint.height / 2 - hint.inset
                startAngle: -90
                sweepAngle: 270
            }
        }
    }

    Rectangle {
        objectName: "aimRing"
        anchors.fill: parent
        anchors.margins: -(Theme.size.focusRing + Theme.space.xxs)
        visible: hint.form === "aim"
        radius: hint.corner - anchors.margins
        color: "transparent"
        border.width: Theme.size.stroke
        border.color: Theme.colors.keyHintRing
    }

    Rectangle {
        objectName: "dragGrip"
        anchors.right: parent.right
        anchors.rightMargin: hint.inset + Theme.space.xxs
        anchors.verticalCenter: parent.verticalCenter
        visible: hint.form === "drag" && !hint.tiny
        width: Theme.size.keyHintDot / 2
        height: width
        radius: width / 2
        color: Theme.colors.keyHintText
    }

    Shadows {
        anchors.fill: parent
        z: -1
        visible: hint.selected
        radius: hint.corner
        specs: Theme.glass.keyCapSelectedGlow
    }

    Row {
        id: content

        anchors.centerIn: parent
        visible: hint.labelled
        spacing: Theme.space.xxs

        Icon {
            anchors.verticalCenter: parent.verticalCenter
            visible: hint.shownIcon !== ""
            name: hint.shownIcon
            color: Theme.colors.keyHintText
        }

        Text {
            anchors.verticalCenter: parent.verticalCenter
            visible: text !== ""
            textFormat: Text.PlainText
            text: hint.text
            color: Theme.colors.keyHintText
            font: hint.large ? Theme.type.monoKeyLarge.font : Theme.type.monoKey.font
        }
    }

    Rectangle {
        objectName: "conflict"
        visible: hint.conflict
        x: -Theme.space.xxs
        y: -Theme.space.xxs
        width: hint.tiny ? Theme.size.keyHintDot : Theme.size.conflictDot
        height: width
        radius: width / 2
        color: Theme.colors.danger

        Rectangle {
            anchors.centerIn: parent
            z: -1
            width: parent.width + 2 * Theme.size.focusRing
            height: width
            radius: width / 2
            color: Theme.glass.conflictRing
        }
    }

    Rectangle {
        objectName: "tag"
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.rightMargin: -Theme.space.xs
        anchors.topMargin: -Theme.space.xs
        visible: hint.tagIcon !== ""
        width: Theme.size.badge
        height: width
        radius: width / 2
        color: Theme.colors.accent

        Icon {
            anchors.centerIn: parent
            name: hint.tagIcon
            size: Theme.size.iconTiny
            color: Theme.colors.textOnAccent
        }
    }
}
