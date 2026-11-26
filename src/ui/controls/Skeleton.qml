import QtQuick
import GameScrcpy.Theme

Rectangle {
    radius: Theme.radius.sm
    gradient: Gradient {
        orientation: Gradient.Horizontal

        GradientStop {
            position: 0
            color: Theme.glass.chip
        }
        GradientStop {
            position: 0.5
            color: Theme.colors.statePress
        }
        GradientStop {
            position: 1
            color: Theme.glass.chip
        }
    }
}
