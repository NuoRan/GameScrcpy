import QtQuick
import GameScrcpy.Theme

Item {
    id: glint

    property real radius: 0
    property real reach: Theme.size.glintReach
    property real depth: Theme.size.glintDepth
    property color color: Theme.glass.glint

    visible: glint.color.a > 0

    Item {
        width: glint.radius
        height: glint.radius
        clip: true

        Rectangle {
            width: 2 * glint.radius
            height: 2 * glint.radius
            radius: glint.radius
            color: "transparent"
            border.width: Theme.size.stroke
            border.color: glint.color
        }
    }

    Rectangle {
        x: glint.radius
        width: Math.max(0, Math.min(glint.reach, glint.width) - glint.radius)
        height: Theme.size.stroke
        gradient: Gradient {
            orientation: Gradient.Horizontal

            GradientStop {
                position: 0
                color: glint.color
            }
            GradientStop {
                position: 1
                color: Theme.clearOf(glint.color)
            }
        }
    }

    Rectangle {
        y: glint.radius
        width: Theme.size.stroke
        height: Math.max(0, Math.min(glint.depth, glint.height) - glint.radius)
        gradient: Gradient {
            GradientStop {
                position: 0
                color: glint.color
            }
            GradientStop {
                position: 1
                color: Theme.clearOf(glint.color)
            }
        }
    }
}
