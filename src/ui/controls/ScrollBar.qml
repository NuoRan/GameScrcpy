import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme

T.ScrollBar {
    id: control

    readonly property bool shown: policy === T.ScrollBar.AlwaysOn
                                  || (size < 1 && (active || hovered || pressed || around.hovered))
    readonly property bool engaged: hovered || pressed

    implicitWidth: vertical ? Theme.size.scrollBarHit : implicitContentWidth + leftPadding + rightPadding
    implicitHeight: horizontal ? Theme.size.scrollBarHit : implicitContentHeight + topPadding + bottomPadding
    padding: Theme.space.xxs
    hoverEnabled: true
    visible: policy !== T.ScrollBar.AlwaysOff && size < 1
    minimumSize: Math.min(1, Theme.size.scrollBarThumbMin / Math.max(1, vertical ? height : width))

    Item {
        parent: control.parent
        width: control.parent ? control.parent.width : 0
        height: control.parent ? control.parent.height : 0

        HoverHandler {
            id: around
        }
    }

    contentItem: Item {
        id: track

        implicitWidth: Theme.size.scrollBarWide
        implicitHeight: Theme.size.scrollBarWide
        opacity: 0

        Rectangle {
            property real thickness: control.engaged ? Theme.size.scrollBarWide : Theme.size.scrollBarThin

            anchors.right: control.vertical ? parent.right : undefined
            anchors.bottom: control.horizontal ? parent.bottom : undefined
            width: control.vertical ? thickness : parent.width
            height: control.horizontal ? thickness : parent.height
            radius: thickness / 2
            color: control.pressed ? Theme.colors.textSecondary : Theme.colors.textTertiary
            opacity: control.engaged ? 1 : Theme.fadedOpacity

            Behavior on thickness {
                NumberAnimation {
                    duration: Theme.motion.fast
                    easing.type: Easing.BezierSpline
                    easing.bezierCurve: Theme.motion.standard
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
                        easing.type: Easing.BezierSpline
                        easing.bezierCurve: Theme.motion.exit
                    }
                }
            }
        ]
    }
}
