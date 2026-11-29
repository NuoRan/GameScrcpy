import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme

T.Pane {
    id: control

    property bool active: false
    property bool lifts: false
    property bool glinted: true
    property bool solid: Theme.reducedTransparency
    property real radius: Theme.radius.lg
    readonly property bool raised: lifts && hovered

    padding: Theme.space.lg
    hoverEnabled: lifts
    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset, contentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset, contentHeight + topPadding + bottomPadding)

    readonly property Item selectionRing: SelectRing {
        parent: control
        visible: control.active
        baseRadius: control.radius
        ink: Theme.glass.select
    }
    readonly property Item focusRing: FocusRing {
        parent: control
        objectName: "cardFocusRing"
        visible: control.visualFocus
        baseRadius: control.radius
        z: 1
    }

    background: GlassPanel {
        level: GlassPanel.Card
        radius: control.radius
        hovered: control.raised
        selected: control.active
        glinted: control.glinted
        solid: control.solid
    }
}
