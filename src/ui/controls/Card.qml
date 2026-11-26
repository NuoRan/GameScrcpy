import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme

T.Pane {
    id: control

    property bool active: false
    property bool lifts: false
    property bool glinted: true
    readonly property bool raised: lifts && hovered

    padding: Theme.space.lg
    hoverEnabled: lifts

    background: GlassPanel {
        level: GlassPanel.Card
        hovered: control.raised
        selected: control.active
        glinted: control.glinted
    }
}
