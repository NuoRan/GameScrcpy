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
        property Component extra: null
        readonly property bool titled: body.detail !== "" || body.extra !== null
        readonly property real lineWidth: line.implicitWidth
        readonly property real lineHeight: line.implicitHeight
        readonly property real detailWidth: detailText.visible ? detailText.implicitWidth : 0
        readonly property real detailHeight: (detailText.visible ? detailText.implicitHeight : 0)
                                             + (extraLoader.active ? Theme.space.sm + extraLoader.implicitHeight : 0)

        spacing: body.titled ? Theme.space.xxs + Theme.size.stroke : 0

        Row {
            id: line

            spacing: Theme.space.sm

            Text {
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: body.text
                font: body.titled ? Theme.type.strong13.font : Theme.type.small.font
                color: body.titled ? Theme.colors.textPrimary : Theme.colors.textSecondary
            }

            Row {
                anchors.verticalCenter: parent.verticalCenter
                visible: body.shortcut !== ""
                spacing: Theme.size.kbdGap

                Repeater {
                    model: body.shortcut === "" ? [] : body.shortcut.split("+")

                    delegate: Keycap {
                        required property string modelData

                        text: modelData
                    }
                }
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
            lineHeightMode: Text.FixedHeight
            lineHeight: Theme.type.small.lineHeight
            font: Theme.type.small.font
            color: Theme.colors.textSecondary
        }

        Loader {
            id: extraLoader

            width: body.width
            active: body.extra !== null
            sourceComponent: body.extra
        }
    }

    component Surface: PopupSurface {
        id: surface

        readonly property Item bodyItem: bodyLoader.item as Item

        parent: control.visible && control.overlayItem !== null ? control.overlayItem : control
        width: control.width
        height: control.height
        opacity: control.opacity
        enabled: false
        z: 1
        radius: Theme.radius.tip
        onParentChanged: control.place()

        Loader {
            id: bodyLoader

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.leftMargin: control.horizontalPadding
            anchors.rightMargin: control.horizontalPadding
            anchors.topMargin: control.verticalPadding
            active: control.visible

            sourceComponent: Body {
                text: control.text
                shortcut: control.shortcut
                detail: control.detail
                extra: control.extra
            }
        }
    }

    property string text
    property string shortcut
    property string detail
    property Component extra: null
    property bool wanted: false
    property int delay: Theme.motion.hoverDelay
    property bool shown: false
    property bool surfaceReached: false
    readonly property bool opened: shown && opacity === 1
    readonly property Surface tipSurface: surfaceLoader.item as Surface
    readonly property Item contentItem: tipSurface
    readonly property Item overlayItem: T.Overlay.overlay
    readonly property real horizontalPadding: Theme.size.tipPaddingH
    readonly property real verticalPadding: Theme.size.tipPaddingV
    readonly property Body body: tipSurface !== null ? tipSurface.bodyItem as Body : null
    readonly property bool titled: control.detail !== "" || control.extra !== null
    readonly property real lineWidth: body !== null ? body.lineWidth : 0
    readonly property real lineHeight: body !== null ? body.lineHeight : 0
    readonly property real detailWidth: body !== null ? body.detailWidth : 0
    readonly property real detailHeight: body !== null ? body.detailHeight : 0

    function place() {
        const surface = surfaceLoader.item as Item
        if (surface === null)
            return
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

    onShownChanged: if (shown) control.surfaceReached = true
    Component.onCompleted: if (shown) control.surfaceReached = true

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
    y: -height - Theme.space.sm
    implicitWidth: control.titled
                   ? Theme.size.tipWidth
                   : Math.min(Theme.size.tipWidth, control.lineWidth + 2 * control.horizontalPadding)
    implicitHeight: control.lineHeight + (control.titled ? Theme.space.xxs + Theme.size.stroke + control.detailHeight : 0)
                    + 2 * control.verticalPadding
    visible: opacity > 0
    opacity: shown ? 1 : 0
    enabled: false

    Behavior on opacity {
        NumberAnimation {
            duration: Theme.motion.fast
        }
    }

    Timer {
        id: revealTimer

        interval: control.delay
        onTriggered: control.shown = true
    }

    Loader {
        id: surfaceLoader

        active: control.surfaceReached
        onItemChanged: control.place()
        sourceComponent: Surface {}
    }
}
