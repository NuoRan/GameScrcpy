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

        radius: face.radius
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

    Loader {
        anchors.fill: face
        active: panel.shadowed && (panel.farShadow.color.a > 0
                                   || panel.level === GlassPanel.Card && Theme.glass.cardHoverFar.color.a > 0)
        sourceComponent: Cast {
            spec: panel.farShadow
        }
    }

    Loader {
        anchors.fill: face
        active: panel.shadowed && (panel.nearShadow.color.a > 0
                                   || panel.level === GlassPanel.Card && Theme.glass.cardHoverNear.color.a > 0)
        sourceComponent: Cast {
            spec: panel.nearShadow
        }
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

    Loader {
        anchors.fill: face
        active: panel.level !== GlassPanel.Card && Theme.glass.glint.a > 0
        sourceComponent: Glint {
            radius: face.radius
        }
    }

    Item {
        id: inner

        anchors.fill: parent
    }
}
