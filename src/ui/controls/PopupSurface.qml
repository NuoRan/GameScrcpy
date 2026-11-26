import QtQuick
import GameScrcpy.Theme

GlassPanel {
    property bool deep: true

    level: GlassPanel.Thick
    radius: Theme.radius.lg
    shadowed: deep
}
