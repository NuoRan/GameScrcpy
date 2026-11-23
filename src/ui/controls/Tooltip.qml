import QtQuick
import GameScrcpy.Theme

Item {
    id: control

    property string text
    property string shortcut
    property string detail
    property bool shown: false
    property int delay: Theme.motion.tooltipDelay
    readonly property bool opened: shown
    readonly property alias contentItem: surface

    x: parent ? (parent.width - width) / 2 : 0
    y: -height - Theme.space.xs
    width: surface.width
    height: surface.height
    opacity: shown ? 1 : 0
    visible: opacity > 0
    enabled: false
    z: 1

    Behavior on opacity {
        NumberAnimation {
            duration: Theme.motion.fast
            easing.type: Easing.BezierSpline
            easing.bezierCurve: shown ? Theme.motion.standard : Theme.motion.exit
        }
    }

    onShownChanged: {
        if (control.shown)
            showTimer.stop()
    }

    function reveal() {
        if (control.delay > 0)
            showTimer.restart()
        else
            control.shown = true
    }

    Timer {
        id: showTimer

        interval: control.delay
        onTriggered: control.shown = true
    }

    PopupSurface {
        id: surface

        width: control.detail === ""
               ? line.implicitWidth + 2 * Theme.space.sm + Theme.space.xxs
               : Math.min(Theme.size.tooltipWide, Math.max(line.implicitWidth, detailText.implicitWidth)
                                                  + 2 * Theme.space.sm + Theme.space.xxs)
        height: control.detail === ""
                ? Theme.size.tooltip
                : line.implicitHeight + Theme.space.xxs + detailText.implicitHeight + 2 * Theme.space.sm
        radius: Theme.radius.sm
        deep: false

        Column {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: Theme.space.sm + Theme.space.xxs
            anchors.rightMargin: Theme.space.sm + Theme.space.xxs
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