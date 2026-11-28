import QtQuick
import GameScrcpy.Theme

Item {
    id: toolbar

    default property alias content: row.data
    property bool pinned: false
    property bool blocked: false
    property bool flat: false
    property int hideDelay: Theme.motion.toolbarHideDelay
    readonly property bool shown: internal.revealed
    readonly property bool hovered: hover.hovered

    function reveal() {
        if (blocked)
            return
        internal.revealed = true
        internal.schedule()
    }

    function conceal() {
        if (pinned || hovered)
            return
        idle.stop()
        internal.revealed = false
    }

    implicitWidth: row.implicitWidth + 2 * Theme.size.capsulePadding
    implicitHeight: Theme.size.capsule
    opacity: internal.revealed ? 1 : 0
    visible: opacity > 0

    Accessible.role: Accessible.ToolBar

    onPinnedChanged: internal.schedule()
    onHideDelayChanged: internal.schedule()
    onHoveredChanged: {
        if (hovered && visible && !blocked)
            internal.revealed = true
        internal.schedule()
    }

    Behavior on opacity {
        id: fade

        NumberAnimation {
            duration: fade.targetValue > 0 ? Theme.motion.fast : Theme.motion.base
            easing.type: Easing.BezierSpline
            easing.bezierCurve: Theme.motion.standard
        }
    }

    QtObject {
        id: internal

        property bool revealed: false

        function schedule() {
            if (revealed && !toolbar.pinned && !toolbar.hovered)
                idle.restart()
            else
                idle.stop()
        }
    }

    Timer {
        id: idle

        interval: toolbar.hideDelay
        onTriggered: toolbar.conceal()
    }

    HoverHandler {
        id: hover
    }

    Item {
        anchors.fill: parent
        transform: Translate {
            y: (toolbar.opacity - 1) * (Theme.space.xs + Theme.space.xxs)
        }

        GlassPanel {
            id: face

            objectName: "face"
            anchors.fill: parent
            visible: !toolbar.flat
            level: GlassPanel.Thick
            radius: height / 2
            tintOverride: Theme.glass.capsule
        }

        Row {
            id: row

            anchors.centerIn: parent
            spacing: Theme.space.xxs
        }
    }

    readonly property var pieces: row.children

    function arrange(order: var) {
        for (const piece of row.children) {
            if (piece.placed !== undefined)
                piece.placed = order.includes(piece)
        }
        ChildOrder.arrange(order)
    }

    function widthOf(mode: string): real {
        const level = mode === "tight" ? 2 : mode === "compact" ? 1 : 0
        let total = 0
        let shown = 0
        for (const piece of pieces) {
            const need = piece.tier ?? "always"
            const hiddenFrom = need === "compact" ? 1 : need === "tight" ? 2 : 3
            if (level >= hiddenFrom)
                continue
            if (piece.placed === false || piece.available === false)
                continue
            const sized = mode === "tight" ? piece.tightWidth : piece.fullWidth
            const width = sized !== undefined ? sized : piece.implicitWidth > 0 ? piece.implicitWidth : piece.width
            if (width <= 0)
                continue
            total += width
            ++shown
        }
        return total + Math.max(0, shown - 1) * row.spacing
    }
}
