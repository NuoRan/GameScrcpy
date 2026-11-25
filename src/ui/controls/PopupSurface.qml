import QtQuick
import QtQuick.Effects
import GameScrcpy.Theme

Item {
    id: surface

    property real radius: Theme.radius.lg
    property bool deep: true

    RectangularShadow {
        visible: !surface.deep
        anchors.fill: glass
        radius: glass.radius
        offset.y: Theme.shadow.keyOffset
        blur: Theme.shadow.keyBlur
        color: Theme.shadow.key
    }

    GlassPanel {
        id: glass

        anchors.fill: parent
        level: GlassPanel.Thick
        radius: surface.radius
        shadowed: surface.deep
    }
}
