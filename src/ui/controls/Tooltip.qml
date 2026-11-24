import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme

Item {
    id: control

    property string text
    property string shortcut
    property string detail
    property bool wanted: false
    property int delay: Theme.motion.tooltipDelay
    property bool shown: false
    readonly property bool opened: shown && opacity === 1
    readonly property alias contentItem: surface
    readonly property Item overlayItem: T.Overlay.overlay
    readonly property real padding: Theme.space.sm + Theme.space.xxs

    function place() {
        const host = surface.parent
        if (host === null || host === control)
            return
        const margin = Theme.space.sm
        const origin = control.mapToItem(host, 0, 0)
        let top = origin.y
        const anchor = control.parent
        if (anchor !== null && (top < margin || top + control.height > host.height - margin)) {
            const flipped = anchor.mapToItem(host, 0, anchor.height - control.y - control.height).y
            if (flipped >= margin && flipped + control.height <= host.height - margin)
                top = flipped
        }
        surface.x = Math.max(margin, Math.min(origin.x, host.width - control.width - margin))
        surface.y = Math.max(margin, Math.min(top, host.height - control.height - margin))
    }

    onWantedChanged: {
        if (!control.wanted) {
            revealTimer.stop()
            control.shown = false
            return
        }
        if (control.delay > 0)
            revealTimer.restart()
        else
            control.shown = true
    }
    onXChanged: control.place()
    onYChanged: control.place()
    onWidthChanged: control.place()
    onHeightChanged: control.place()

    x: parent ? (parent.width - width) / 2 : 0
    y: -height - Theme.space.xs
    implicitWidth: control.detail === ""
                   ? line.implicitWidth + 2 * control.padding
                   : Math.min(Theme.size.tooltipWide, Math.max(line.implicitWidth, detailText.implicitWidth)
                                                      + 2 * control.padding)
    implicitHeight: control.detail === ""
                    ? Theme.size.tooltip
                    : line.implicitHeight + Theme.space.xxs + detailText.implicitHeight + 2 * Theme.space.sm
    visible: opacity > 0
    opacity: shown ? 1 : 0
    enabled: false

    Behavior on opacity {
        NumberAnimation {
            duration: Theme.motion.fast
            easing.type: Easing.BezierSpline
            easing.bezierCurve: control.shown ? Theme.motion.standard : Theme.motion.exit
        }
    }

    Timer {
        id: revealTimer

        interval: control.delay
        onTriggered: control.shown = true
    }

    PopupSurface {
        id: surface

        parent: control.visible && control.overlayItem !== null ? control.overlayItem : control
        width: control.width
        height: control.height
        opacity: control.opacity
        enabled: false
        z: 1
        radius: Theme.radius.sm
        deep: false
        onParentChanged: control.place()

        Column {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: control.padding
            anchors.rightMargin: control.padding
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.xxs

            Row {
                id: line

                spacing: Theme.space.sm

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: control.text
                    font.pixelSize: Theme.type.caption.size
                    font.weight: control.detail === "" ? Font.Normal : Theme.type.label.weight
                    color: Theme.colors.textPrimary
                }

                Keycap {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: control.shortcut !== ""
                    text: control.shortcut
                }
            }

            Text {
                id: detailText

                objectName: "tooltipDetail"
                visible: control.detail !== ""
                width: parent.width
                textFormat: Text.PlainText
                text: control.detail
                wrapMode: Text.Wrap
                lineHeight: 1.15
                font.pixelSize: Theme.type.caption.size
                color: Theme.colors.textSecondary
            }
        }
    }
}
