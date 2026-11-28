pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Rectangle {
    id: card

    property string vendorId: {
        if (card.chosenVendor >= 0 && card.chosenVendor < setup.vendors.length)
            return setup.vendors[card.chosenVendor].id
        const lead = DeviceManager.leadDevice.vendor ?? ""
        return lead !== "" ? lead : (setup.vendors[0]?.id ?? "other")
    }
    property int chosen: -1
    property int chosenVendor: -1
    readonly property var steps: setup.steps
    readonly property int keyStep: {
        const input = card.steps.findIndex(entry => entry.screen === "input")
        return input >= 0 ? input : Math.max(0, card.steps.findIndex(entry => entry.screen === "developer"))
    }
    readonly property int shown: card.chosen >= 0 ? card.chosen : card.keyStep
    readonly property var current: card.steps[Math.min(card.shown, card.steps.length - 1)]

    function moveDot(by: int, from: int, event: KeyEvent) {
        const next = from + by
        if (next < 0 || next >= card.steps.length) {
            event.accepted = false
            return
        }
        card.chosen = next
        const item = dotRepeater.itemAt(next)
        if (item !== null)
            item.forceActiveFocus(Qt.TabFocusReason)
    }

    signal linkActivated(string link)

    implicitHeight: Math.max(textColumn.implicitHeight, art.implicitHeight)
    radius: Theme.radius.xl
    color: Theme.colors.bgOverlay
    border.width: Theme.size.stroke
    border.color: Theme.colors.strokeSubtle
    clip: true

    SetupSteps {
        id: setup

        vendorId: card.vendorId
        rich: true
    }

    Column {
        id: textColumn

        x: Theme.space.xl
        width: card.width - Theme.size.helpStepsArt - 2 * Theme.space.xl
        topPadding: Theme.space.lg + Theme.space.xxs
        bottomPadding: Theme.space.xl
        spacing: Theme.space.xl

        Flow {
            width: parent.width
            spacing: Theme.space.sm - Theme.space.xxs

            Text {
                height: Theme.size.chip
                rightPadding: Theme.space.xs
                verticalAlignment: Text.AlignVCenter
                textFormat: Text.PlainText
                text: qsTr("Your phone")
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }

            Repeater {
                model: setup.vendors

                delegate: FilterChip {
                    id: chip

                    required property var modelData
                    required property int index

                    objectName: "helpVendor"
                    text: setup.text(chip.modelData.name)
                    selected: chip.modelData.id === card.vendorId
                    onClicked: {
                        card.chosen = -1
                        card.chosenVendor = chip.index
                    }
                }
            }
        }

        HelpSteps {
            id: stepList

            width: parent.width
            interactive: true
            current: card.shown
            items: card.steps.map(entry => ({ title: entry.title, html: entry.detail, note: entry.note }))
            onPicked: index => card.chosen = index
            onLinkActivated: link => card.linkActivated(link)
        }
    }

    Rectangle {
        id: art

        readonly property real phoneScale: 0.8

        anchors.right: parent.right
        width: Theme.size.helpStepsArt
        height: card.height
        implicitHeight: phone.height * art.phoneScale + dots.height + 3 * Theme.space.lg + Theme.space.xxs
        color: Theme.colors.bgSunken

        Rectangle {
            width: Theme.size.stroke
            height: parent.height
            color: Theme.colors.strokeSubtle
        }

        Item {
            anchors.horizontalCenter: parent.horizontalCenter
            y: (parent.height - height - dots.height - Theme.space.lg) / 2
            width: phone.width * art.phoneScale
            height: phone.height * art.phoneScale

            GuidePhone {
                id: phone

                transformOrigin: Item.TopLeft
                scale: art.phoneScale
                screen: card.current.screen
                title: card.current.phoneTitle
                target: card.current.target
            }
        }

        Row {
            id: dots

            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Theme.space.lg + Theme.space.xxs
            spacing: Theme.space.sm - Theme.space.xxs

            Repeater {
                id: dotRepeater

                model: card.steps.length

                delegate: Rectangle {
                    id: dot

                    required property int index

                    objectName: "helpDot"
                    width: dot.index === card.shown ? Theme.size.guideDotActive : Theme.size.guideDot
                    height: Theme.size.guideDot
                    radius: height / 2
                    color: dot.index === card.shown ? Theme.colors.accent : Theme.colors.strokeStrong

                    Behavior on width {
                        NumberAnimation {
                            duration: Theme.motion.base
                            easing.type: Easing.BezierSpline
                            easing.bezierCurve: Theme.motion.standard
                        }
                    }

                    activeFocusOnTab: true
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Step %1").arg(dot.index + 1)
                    Accessible.checked: dot.index === card.shown
                    Accessible.onPressAction: card.chosen = dot.index
                    Keys.onSpacePressed: card.chosen = dot.index
                    Keys.onReturnPressed: card.chosen = dot.index
                    Keys.onEnterPressed: card.chosen = dot.index
                    Keys.onLeftPressed: event => card.moveDot(-1, dot.index, event)
                    Keys.onRightPressed: event => card.moveDot(1, dot.index, event)

                    FocusRing {
                        visible: dot.activeFocus
                        baseRadius: dot.radius
                    }

                    TapHandler {
                        onTapped: card.chosen = dot.index
                    }

                    HoverHandler {
                        cursorShape: Qt.PointingHandCursor
                    }
                }
            }
        }
    }
}
