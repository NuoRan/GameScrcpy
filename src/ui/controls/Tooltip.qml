pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme

Item {
    id: control

    component Body: Column {
        id: body

        property string text
        property string shortcut
        property string detail
        readonly property real lineWidth: line.implicitWidth
        readonly property real lineHeight: line.implicitHeight
        readonly property real detailWidth: detailText.implicitWidth
        readonly property real detailHeight: detailText.implicitHeight

        spacing: Theme.space.xxs

        Row {
            id: line

            spacing: Theme.space.sm

            Text {
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: body.text
                font.pixelSize: Theme.type.caption.size
                font.weight: body.detail === "" ? Font.Normal : Theme.type.label.weight
                color: Theme.colors.textPrimary
            }

            Keycap {
                anchors.verticalCenter: parent.verticalCenter
                visible: body.shortcut !== ""
                text: body.shortcut
            }
        }

        Text {
            id: detailText

            objectName: "tooltipDetail"
            visible: body.detail !== ""
            width: body.width
            textFormat: Text.PlainText
            text: body.detail
            wrapMode: Text.Wrap
            lineHeight: 1.15
            font.pixelSize: Theme.type.caption.size
            color: Theme.colors.textSecondary
        }
    }

    property string text
    property string shortcut
    property string detail
    property Component body: null
    property real radius: Theme.radius.sm
    property bool takesClicks: false
    property bool wanted: false
    property int delay: Theme.motion.tooltipDelay
    property bool shown: false
    readonly property bool opened: shown && opacity === 1
    readonly property alias contentItem: surface
    readonly property Item overlayItem: T.Overlay.overlay
    readonly property real padding: Theme.space.sm + Theme.space.xxs
    readonly property Body bodyItem: body === null ? bodyLoader.item as Body : null
    readonly property Item richItem: body !== null && richLoader.item !== null ? richLoader.item : null
    readonly property real lineWidth: bodyItem !== null ? bodyItem.lineWidth : 0
    readonly property real lineHeight: bodyItem !== null ? bodyItem.lineHeight : 0
    readonly property real detailWidth: bodyItem !== null ? bodyItem.detailWidth : 0
    readonly property real detailHeight: bodyItem !== null ? bodyItem.detailHeight : 0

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
    implicitWidth: control.body !== null
                   ? (control.richItem !== null ? Math.min(Theme.size.infoCard, control.richItem.implicitWidth)
                                                  + 2 * control.padding : 0)
                   : control.detail === ""
                     ? control.lineWidth + 2 * control.padding
                     : Math.min(Theme.size.tooltipWide, Math.max(control.lineWidth, control.detailWidth)
                                                        + 2 * control.padding)
    implicitHeight: control.body !== null
                    ? (control.richItem !== null ? control.richItem.implicitHeight + 2 * control.padding : 0)
                    : control.detail === ""
                      ? Theme.size.tooltip
                      : control.lineHeight + Theme.space.xxs + control.detailHeight + 2 * Theme.space.sm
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
        radius: control.radius
        deep: false
        onParentChanged: control.place()

        Loader {
            id: bodyLoader

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: control.padding
            anchors.rightMargin: control.padding
            anchors.verticalCenter: parent.verticalCenter
            active: control.visible && control.body === null

            sourceComponent: Body {
                text: control.text
                shortcut: control.shortcut
                detail: control.detail
            }
        }

        Loader {
            id: richLoader

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: control.padding
            anchors.rightMargin: control.padding
            anchors.verticalCenter: parent.verticalCenter
            active: control.body !== null && control.visible

            sourceComponent: control.body
        }
    }
}
