pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Icons

Item {
    id: art

    property string kind: "welcome"
    readonly property bool moving: !Theme.reducedMotion && art.visible && art.Window.active
    property real flow: 0

    NumberAnimation {
        target: art
        property: "flow"
        from: 0
        to: 1
        duration: 3 * Theme.motion.pulse / 2
        loops: Animation.Infinite
        running: art.moving
    }

    Item {
        id: welcome

        anchors.fill: parent
        visible: art.kind === "welcome"

        Rectangle {
            id: welcomeHalo

            property real spread: 0

            anchors.centerIn: parent
            width: welcomeTile.width + spread * Theme.space.xxl
            height: width
            radius: Theme.radius.xxl
            color: "transparent"
            border.width: Theme.size.focusRing
            border.color: Theme.colors.accentEdge
            opacity: 1 - welcomeHalo.spread

            SequentialAnimation on spread {
                running: art.moving
                loops: Animation.Infinite

                NumberAnimation {
                    from: 0
                    to: 1
                    duration: Theme.motion.tourRing
                    easing.type: Easing.OutCubic
                }
                PauseAnimation {
                    duration: Theme.motion.tourRing / 2
                }
            }
        }

        Rectangle {
            id: welcomeTile

            anchors.centerIn: parent
            width: Theme.size.iconHero + Theme.space.lg
            height: width
            radius: Theme.radius.xl
            color: Theme.colors.accent

            Icon {
                anchors.centerIn: parent
                name: "sparkles"
                size: Theme.size.iconHero
                color: Theme.colors.textOnAccent
            }
        }
    }

    Item {
        id: connect

        anchors.fill: parent
        visible: art.kind === "connect"

        Row {
            anchors.centerIn: parent
            spacing: Theme.size.tourArtSpread

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.size.previewLong
                height: Theme.size.previewShort
                radius: Theme.radius.md
                color: "transparent"
                border.width: Theme.size.focusRing
                border.color: Theme.colors.textTertiary
            }

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.size.phoneWidth
                height: Theme.size.phoneHeight
                radius: Theme.radius.md
                color: "transparent"
                border.width: Theme.size.focusRing
                border.color: Theme.colors.textTertiary
            }
        }

        Rectangle {
            id: cable

            anchors.centerIn: parent
            width: Theme.size.tourArtSpread + Theme.space.md
            height: Theme.size.focusRing
            color: Theme.colors.strokeStrong
        }

        Rectangle {
            x: cable.x + cable.width * art.flow - width / 2
            y: cable.y + cable.height / 2 - height / 2
            width: Theme.size.tourDot
            height: width
            radius: width / 2
            color: Theme.colors.accent
        }
    }

    Item {
        id: click

        anchors.fill: parent
        visible: art.kind === "click"

        Rectangle {
            id: mirrorButton

            anchors.centerIn: parent
            width: Theme.size.previewLong
            height: Theme.size.button
            radius: Theme.radius.md
            color: Theme.colors.accent

            Text {
                anchors.centerIn: parent
                textFormat: Text.PlainText
                text: qsTr("Mirroring")
                color: Theme.colors.textOnAccent
                font.pixelSize: Theme.type.cap.size
                font.weight: Font.DemiBold
            }
        }

        Icon {
            x: mirrorButton.x + mirrorButton.width * 0.62 + Theme.space.lg * art.flow
            y: mirrorButton.y + mirrorButton.height * 0.55 - Theme.space.lg * art.flow
            name: "mouse-pointer-click"
            size: Theme.size.icon
            color: Theme.colors.textPrimary
        }
    }

    Item {
        id: keys

        anchors.fill: parent
        visible: art.kind === "keys"

        Row {
            anchors.centerIn: parent
            anchors.horizontalCenterOffset: -Theme.size.tourArtSpread
            spacing: Theme.space.xs

            Repeater {
                model: ["W", "A", "S", "D"]

                Rectangle {
                    id: keycap

                    required property string modelData
                    required property int index

                    readonly property bool lit: index === Math.floor(art.flow * 4)

                    width: Theme.size.button
                    height: width
                    radius: Theme.radius.sm
                    color: keycap.lit ? Theme.colors.accentSubtle : Theme.colors.bgElevated
                    border.width: Theme.size.stroke
                    border.color: keycap.lit ? Theme.colors.accentLine : Theme.colors.strokeStrong

                    Text {
                        anchors.centerIn: parent
                        textFormat: Text.PlainText
                        text: keycap.modelData
                        color: Theme.colors.textPrimary
                        font.pixelSize: Theme.type.cap.size
                        font.weight: Font.DemiBold
                    }
                }
            }
        }

        Rectangle {
            id: stick

            anchors.verticalCenter: parent.verticalCenter
            anchors.left: parent.horizontalCenter
            anchors.leftMargin: Theme.space.xxl
            width: Theme.size.componentTile
            height: width
            radius: width / 2
            color: "transparent"
            border.width: Theme.size.stroke
            border.color: Theme.colors.strokeStrong

            Rectangle {
                anchors.centerIn: parent
                anchors.verticalCenterOffset: -Theme.space.lg * art.flow
                width: Theme.size.icon
                height: width
                radius: width / 2
                color: Theme.colors.accent
            }
        }
    }

    Item {
        id: blueprint

        anchors.fill: parent
        visible: art.kind === "blueprint"

        Row {
            anchors.centerIn: parent
            spacing: Theme.space.xxl

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.size.stepWidth
                height: Theme.size.button
                radius: Theme.radius.sm
                color: Theme.colors.bpNode
                border.width: Theme.size.stroke
                border.color: Theme.colors.bpNodeStroke

                Text {
                    anchors.centerIn: parent
                    textFormat: Text.PlainText
                    text: qsTr("Press F")
                    color: Theme.colors.bpEventInk
                    font.pixelSize: Theme.type.micro.size
                    font.weight: Theme.type.micro.weight
                }
            }

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.size.stepWidth - Theme.space.x4
                height: Theme.size.button
                radius: Theme.radius.sm
                color: Theme.colors.bpNode
                border.width: Theme.size.stroke
                border.color: Theme.colors.bpNodeStroke

                Text {
                    anchors.centerIn: parent
                    textFormat: Text.PlainText
                    text: qsTr("Find a picture")
                    color: Theme.colors.bpVisionInk
                    font.pixelSize: Theme.type.micro.size
                    font.weight: Theme.type.micro.weight
                }
            }
        }

        Row {
            anchors.centerIn: parent
            anchors.horizontalCenterOffset: -Theme.size.stepWidth / 2 - Theme.space.md
            spacing: Theme.space.xxs

            Repeater {
                model: 3

                Rectangle {
                    width: Theme.space.sm
                    height: Theme.size.tourDot
                    radius: width / 2
                    color: Theme.colors.bpExec
                }
            }
        }

        Row {
            anchors.centerIn: parent
            anchors.horizontalCenterOffset: Theme.size.stepWidth / 2 - Theme.space.x3
            spacing: Theme.space.xxs

            Repeater {
                model: 3

                Rectangle {
                    width: Theme.space.sm
                    height: Theme.size.tourDot
                    radius: width / 2
                    color: Theme.colors.bpExec
                }
            }
        }
    }

    Item {
        id: assistant

        anchors.fill: parent
        visible: art.kind === "assistant"

        Rectangle {
            id: bubbleFace

            anchors.centerIn: parent
            width: Math.min(parent.width - 2 * Theme.size.tourArtMargin, Theme.size.aiModelPicker)
            height: steps.implicitHeight + 2 * Theme.space.md
            radius: Theme.radius.md
            color: Theme.colors.bgElevated
            border.width: Theme.size.stroke
            border.color: Theme.colors.strokeDefault

            Column {
                id: steps

                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: Theme.space.md
                anchors.rightMargin: Theme.space.md
                spacing: Theme.space.xxs

                Repeater {
                    model: [qsTr("Reading the profile"), qsTr("Looking at the picture"),
                            qsTr("Changing F, asking first")]

                    Row {
                        id: stepRow

                        required property string modelData

                        width: steps.width
                        spacing: Theme.space.xs + Theme.space.xxs

                        Icon {
                            anchors.verticalCenter: parent.verticalCenter
                            name: "check"
                            size: Theme.size.iconSmall
                            color: Theme.colors.successText
                        }

                        Text {
                            width: stepRow.width - Theme.size.iconSmall - stepRow.spacing
                            textFormat: Text.PlainText
                            text: stepRow.modelData
                            color: Theme.colors.textSecondary
                            font.pixelSize: Theme.type.cap.size
                            elide: Text.ElideRight
                        }
                    }
                }
            }
        }
    }
}
