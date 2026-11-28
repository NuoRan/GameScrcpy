pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls

Column {
    id: list

    property var items: []
    property int current: -1
    property bool interactive: false

    signal picked(int index)
    signal linkActivated(string link)

    spacing: Theme.space.md + Theme.space.xxs

    Repeater {
        id: steps

        model: list.items

        delegate: Item {
            id: step

            required property var modelData
            required property int index
            readonly property bool lit: step.index === list.current

            objectName: "helpStep"
            width: list.width
            height: Math.max(number.height, body.implicitHeight)

            activeFocusOnTab: list.interactive
            Accessible.role: list.interactive ? Accessible.Button : Accessible.ListItem
            Accessible.name: (step.index + 1) + ". " + titleText.plain
            Accessible.checked: step.lit
            Accessible.onPressAction: if (list.interactive) list.picked(step.index)
            Keys.onSpacePressed: list.picked(step.index)
            Keys.onReturnPressed: list.picked(step.index)
            Keys.onEnterPressed: list.picked(step.index)
            Keys.onUpPressed: event => step.move(-1, event)
            Keys.onDownPressed: event => step.move(1, event)

            function move(by: int, event: KeyEvent) {
                const next = step.index + by
                if (next < 0 || next >= list.items.length) {
                    event.accepted = false
                    return
                }
                list.picked(next)
                const item = steps.itemAt(next)
                if (item !== null)
                    item.forceActiveFocus(Qt.TabFocusReason)
            }

            FocusRing {
                visible: step.activeFocus
                baseRadius: Theme.radius.md
            }

            Rectangle {
                id: number

                width: Theme.size.helpStepNumber
                height: width
                radius: width / 2
                color: step.lit ? Theme.colors.accent : Theme.glass.chip

                Behavior on color {
                    ColorAnimation {
                        duration: Theme.motion.fast
                    }
                }

                Text {
                    anchors.centerIn: parent
                    textFormat: Text.PlainText
                    text: step.index + 1
                    color: step.lit ? Theme.colors.textOnAccent : Theme.colors.textSecondary
                    font: Theme.type.capStrong.figures
                }
            }

            Column {
                id: body

                x: Theme.size.helpStepColumn + Theme.space.md
                width: step.width - x

                HelpText {
                    id: titleText

                    visible: (step.modelData.title ?? "") !== ""
                    width: parent.width
                    html: (step.modelData.title ?? "").replace(/;font-weight:\d+/g, "")
                    color: Theme.colors.textPrimary
                    font: Theme.type.label.font
                    lineSize: Theme.type.label.lineHeight
                    onLinkActivated: link => list.linkActivated(link)
                }

                HelpText {
                    visible: (step.modelData.html ?? "") !== ""
                    width: parent.width
                    topPadding: Theme.space.xxs + Theme.space.xxs / 2
                    html: step.modelData.html ?? ""
                    font: Theme.type.cap.font
                    lineSize: Theme.size.helpStepLine
                    onLinkActivated: link => list.linkActivated(link)
                }

                Text {
                    visible: text !== ""
                    width: parent.width
                    topPadding: Theme.space.xxs
                    textFormat: Text.PlainText
                    text: step.modelData.note ?? ""
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                    lineHeight: Theme.size.helpStepLine
                    lineHeightMode: Text.FixedHeight
                    wrapMode: Text.Wrap
                }
            }

            HoverHandler {
                enabled: list.interactive
                cursorShape: Qt.PointingHandCursor
            }

            TapHandler {
                enabled: list.interactive
                onTapped: list.picked(step.index)
            }
        }
    }
}
