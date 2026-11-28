import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme

T.ScrollBar {
    id: control

    readonly property bool shown: policy === T.ScrollBar.AlwaysOn || size < 1
    readonly property bool engaged: hovered || pressed
    readonly property real thickness: engaged ? Theme.size.scrollBarWide : Theme.size.scrollBar

    implicitWidth: vertical ? Theme.size.scrollBarHit : implicitContentWidth + leftPadding + rightPadding
    implicitHeight: horizontal ? Theme.size.scrollBarHit : implicitContentHeight + topPadding + bottomPadding
    padding: Theme.size.scrollBarInset
    hoverEnabled: true
    visible: policy !== T.ScrollBar.AlwaysOff && size < 1
    minimumSize: Math.min(1, Theme.size.scrollBarThumbMin / Math.max(1, vertical ? height : width))

    Accessible.role: Accessible.ScrollBar

    contentItem: Item {
        id: track

        implicitWidth: Theme.size.scrollBar
        implicitHeight: Theme.size.scrollBar
        opacity: 0

        Rectangle {
            anchors.right: control.vertical ? parent.right : undefined
            anchors.bottom: control.horizontal ? parent.bottom : undefined
            width: control.vertical ? control.thickness : parent.width
            height: control.horizontal ? control.thickness : parent.height
            radius: control.thickness / 2
            color: control.engaged ? Theme.colors.textTertiary : Theme.colors.strokeStrong

            Behavior on color {
                ColorAnimation {
                    duration: Theme.motion.fast
                }
            }
        }

        states: State {
            name: "shown"
            when: control.shown

            PropertyChanges {
                track.opacity: 1
            }
        }

        transitions: [
            Transition {
                to: "shown"

                NumberAnimation {
                    property: "opacity"
                    duration: Theme.motion.fast
                }
            },
            Transition {
                from: "shown"

                SequentialAnimation {
                    PauseAnimation {
                        duration: Theme.motion.scrollBarLinger
                    }
                    NumberAnimation {
                        property: "opacity"
                        duration: Theme.motion.base
                    }
                }
            }
        ]
    }
}
