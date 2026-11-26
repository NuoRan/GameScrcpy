import QtQuick
import GameScrcpy.Theme

Item {
    id: panel

    enum Level {
        Island,
        Card,
        Thick,
        Well
    }

    property int level: GlassPanel.Island
    property real radius: panel.level === GlassPanel.Island ? Theme.radius.xl
                          : panel.level === GlassPanel.Thick ? Theme.radius.lg
                          : panel.level === GlassPanel.Well ? Theme.radius.md : Theme.radius.lg
    property bool shadowed: true
    property bool hovered: false
    property bool selected: false
    property bool glinted: panel.level === GlassPanel.Island || panel.level === GlassPanel.Card
    property bool outlined: panel.level === GlassPanel.Thick
    property bool frosted: panel.level === GlassPanel.Thick
    property real blur: Theme.glass.thickBlur
    property color tintOverride: "transparent"
    property bool bare: false
    property bool clipped: false
    property bool solid: Theme.reducedTransparency
    default property alias content: inner.data

    readonly property color tint: {
        if (panel.tintOverride.a > 0)
            return panel.tintOverride
        const glass = Theme.glass
        switch (panel.level) {
        case GlassPanel.Card:
            if (panel.hovered || panel.selected)
                return panel.solid ? glass.cardHoverSolid : glass.cardHoverClear
            return panel.solid ? glass.cardSolid : glass.cardClear
        case GlassPanel.Thick:
            return panel.solid ? glass.thickSolid : glass.thickClear
        case GlassPanel.Well:
            return glass.well
        }
        return panel.solid ? glass.islandSolid : glass.islandClear
    }
    readonly property var shadowSpecs: {
        if (!panel.shadowed)
            return []
        switch (panel.level) {
        case GlassPanel.Card:
            return panel.hovered || panel.selected ? Theme.glass.cardHoverShadow : Theme.glass.cardShadow
        case GlassPanel.Thick:
            return Theme.glass.floatShadow
        case GlassPanel.Well:
            return []
        }
        return Theme.glass.islandShadow
    }

    Shadows {
        anchors.fill: parent
        visible: !panel.bare
        radius: panel.radius
        specs: panel.shadowSpecs
    }

    Frosted {
        anchors.fill: parent
        radius: panel.radius
        blur: panel.blur
        visible: panel.frosted && !panel.bare && !panel.solid
    }

    Rectangle {
        objectName: "face"
        anchors.fill: parent
        visible: !panel.bare
        radius: panel.radius
        color: panel.tint
        border.width: panel.level === GlassPanel.Well ? Theme.size.stroke : 0
        border.color: Theme.glass.wellStroke

        Behavior on color {
            ColorAnimation {
                duration: Theme.motion.fast
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        anchors.margins: -Theme.size.stroke
        visible: panel.outlined && !panel.bare
        radius: panel.radius + Theme.size.stroke
        color: "transparent"
        border.width: Theme.size.stroke
        border.color: Theme.colors.strokeDefault
    }

    Rectangle {
        anchors.fill: parent
        anchors.margins: -Theme.size.strokeBold
        visible: panel.selected
        radius: panel.radius + Theme.size.strokeBold
        color: "transparent"
        border.width: Theme.size.strokeBold
        border.color: Theme.glass.select
    }

    Item {
        id: inner

        anchors.fill: parent
        clip: panel.clipped
    }

    Glint {
        anchors.fill: parent
        visible: panel.glinted && !panel.bare && color.a > 0
        radius: panel.radius
    }
}
