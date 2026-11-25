import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme

T.Pane {
    id: control

    property bool active: false
    property bool lifts: false
    readonly property bool raised: lifts && hovered

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            contentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             contentHeight + topPadding + bottomPadding)
    padding: Theme.space.lg
    horizontalPadding: Theme.space.lg + Theme.space.xxs
    hoverEnabled: lifts

    transform: Translate {
        y: control.raised ? -Theme.motion.lift : 0

        Behavior on y {
            enabled: !Theme.reducedMotion

            SpringAnimation {
                spring: Theme.motion.springSnapStrength
                damping: Theme.motion.springSnapDamping
            }
        }
    }

    background: GlassPanel {
        id: glass

        level: GlassPanel.Card
        radius: Theme.radius.lg
        hovered: control.raised

        Rectangle {
            anchors.fill: parent
            radius: glass.radius
            color: "transparent"
            border.width: Theme.size.selectStroke
            border.color: Theme.colors.accentSelect
            opacity: control.active ? 1 : 0

            Behavior on opacity {
                NumberAnimation {
                    duration: Theme.motion.fast
                    easing.type: Easing.BezierSpline
                    easing.bezierCurve: Theme.motion.standard
                }
            }
        }
    }
}
