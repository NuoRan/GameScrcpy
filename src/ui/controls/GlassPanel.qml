pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme

Item {
    id: panel

    enum Level {
        Island,
        Card,
        Thick
    }

    property int level: GlassPanel.Island
    property real radius: Theme.radius.xl
    property bool shadowed: true
    property bool hovered: false
    default property alias content: inner.data
    readonly property color tint: {
        switch (level) {
        case GlassPanel.Card:
            return hovered ? Theme.glass.cardHover : Theme.glass.card
        case GlassPanel.Thick:
            return Theme.glass.thick
        default:
            return Theme.glass.island
        }
    }
    readonly property ShadowSpec farShadow: {
        switch (level) {
        case GlassPanel.Card:
            return hovered ? Theme.glass.cardHoverFar : Theme.glass.cardFar
        case GlassPanel.Thick:
            return Theme.glass.floatFar
        default:
            return Theme.glass.islandFar
        }
    }
    readonly property ShadowSpec nearShadow: {
        switch (level) {
        case GlassPanel.Card:
            return hovered ? Theme.glass.cardHoverNear : Theme.glass.cardNear
        case GlassPanel.Thick:
            return Theme.glass.floatNear
        default:
            return Theme.glass.islandNear
        }
    }

    component Cast: SoftShadow {
        required property ShadowSpec spec

        anchors.fill: face
        radius: face.radius
        visible: panel.shadowed
        color: spec.color
        blur: spec.blur
        spread: spec.spread
        offset: spec.offset

        Behavior on color {
            ColorAnimation {
                duration: Theme.motion.base
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
        }
        Behavior on blur {
            NumberAnimation {
                duration: Theme.motion.base
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
        }
        Behavior on offset {
            NumberAnimation {
                duration: Theme.motion.base
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
        }
        Behavior on spread {
            NumberAnimation {
                duration: Theme.motion.base
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
        }
    }

    Cast {
        spec: panel.farShadow
    }

    Cast {
        spec: panel.nearShadow
    }

    Rectangle {
        id: face

        anchors.fill: parent
        radius: panel.radius
        color: panel.tint

        Behavior on color {
            ColorAnimation {
                duration: Theme.motion.fade
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
        }
    }

    Glint {
        anchors.fill: face
        radius: face.radius
        visible: panel.level !== GlassPanel.Card && color.a > 0
    }

    Item {
        id: inner

        anchors.fill: parent
    }
}
