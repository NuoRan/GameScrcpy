import QtQuick
import GameScrcpy.Theme

Rectangle {
    id: logo

    implicitWidth: Theme.size.logo
    implicitHeight: Theme.size.logo
    radius: Theme.radius.sm
    border.width: Theme.size.stroke
    border.color: Theme.glass.brandEdge
    gradient: Gradient {
        orientation: Gradient.Horizontal

        GradientStop {
            position: 0
            color: Theme.glass.brandFrom
        }
        GradientStop {
            position: 0.55
            color: Theme.glass.brandMid
        }
        GradientStop {
            position: 1
            color: Theme.glass.brandTo
        }
    }

    Rectangle {
        x: Math.round(logo.width * 5 / 18)
        y: Math.round(logo.height * 4 / 18)
        width: Math.round(logo.width * 8 / 18)
        height: Math.round(logo.height * 10 / 18)
        radius: Theme.radius.xs / 2
        color: "transparent"
        border.width: Theme.size.stroke * 1.6
        border.color: Theme.glass.brandInk
    }

    Accessible.ignored: true
}
