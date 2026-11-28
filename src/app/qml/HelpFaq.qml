pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons

Column {
    id: faq

    property var categories: []
    property int category: -1
    property var opened: ({})
    property var rows: new Map()
    readonly property var tones: ["azure", "orange", "lime", "teal", "rose", "amber"]
    readonly property var questions: {
        const all = []
        faq.categories.forEach((group, index) => {
            for (const question of group.questions ?? [])
                all.push(Object.assign({ group: index, groupTitle: group.title ?? "", icon: group.icon ?? "circle-help",
                                         tone: group.tone || faq.tones[index % faq.tones.length] }, question))
        })
        return all
    }
    readonly property var visibleQuestions: faq.category < 0 ? faq.questions
                                                            : faq.questions.filter(question => question.group === faq.category)

    signal linkActivated(string link)
    signal anchorRegistered(string anchor)

    function register(anchor: string, item: Item) {
        if (anchor === "")
            return
        faq.rows.set(anchor, item)
        faq.anchorRegistered(anchor)
    }

    function forget(anchor: string, item: Item) {
        if (faq.rows.get(anchor) === item)
            faq.rows.delete(anchor)
    }

    function setOpen(anchor: string, open: bool) {
        const next = Object.assign({}, faq.opened)
        next[anchor] = open
        faq.opened = next
    }

    function target(anchor: string): Item {
        const question = faq.questions.find(entry => entry.anchor === anchor)
        if (question !== undefined) {
            if (faq.category >= 0 && faq.category !== question.group)
                faq.category = -1
            faq.setOpen(anchor, true)
            return faq.rows.get(anchor) ?? null
        }
        const group = faq.categories.findIndex(entry => entry.anchor === anchor)
        if (group >= 0) {
            faq.category = group
            return chips
        }
        return null
    }

    onCategoriesChanged: {
        faq.category = -1
        faq.opened = {}
    }

    Flow {
        id: chips

        width: parent.width
        topPadding: Theme.space.md + Theme.space.xxs
        spacing: Theme.space.sm - Theme.space.xxs

        FilterChip {
            objectName: "helpFaqAll"
            text: qsTr("All")
            count: faq.questions.length
            selected: faq.category < 0
            onClicked: faq.category = -1
        }

        Repeater {
            model: faq.categories

            delegate: FilterChip {
                id: chip

                required property var modelData
                required property int index

                objectName: "helpFaqCategory"
                text: chip.modelData.title ?? ""
                count: (chip.modelData.questions ?? []).length
                selected: faq.category === chip.index
                onClicked: faq.category = chip.index
            }
        }
    }

    Item {
        width: parent.width
        height: Theme.space.md
    }

    Item {
        width: parent.width
        height: list.implicitHeight

        GlassPanel {
            anchors.fill: parent
            level: GlassPanel.Card
            radius: Theme.radius.lg
            clipped: true
        }

        Column {
            id: list

            width: parent.width

            Repeater {
                model: faq.visibleQuestions

                delegate: Column {
                    id: row

                    required property var modelData
                    required property int index
                    readonly property bool open: faq.opened[row.modelData.anchor] === true

                    objectName: "helpQuestion"
                    width: list.width

                    Component.onCompleted: faq.register(row.modelData.anchor, row)
                    Component.onDestruction: faq.forget(row.modelData.anchor, row)

                    T.AbstractButton {
                        id: header

                        width: parent.width
                        height: Math.max(Theme.size.helpFaqRow, questionText.implicitHeight + 2 * Theme.space.md)
                        hoverEnabled: true
                        focusPolicy: Qt.StrongFocus
                        onClicked: faq.setOpen(row.modelData.anchor, !row.open)

                        Accessible.role: Accessible.Button
                        Accessible.name: questionText.text
                        Accessible.checkable: true
                        Accessible.checked: row.open

                        background: Item {
                            Rectangle {
                                anchors.fill: parent
                                color: header.hovered && !row.open ? Theme.colors.stateHover : "transparent"
                            }

                            Rectangle {
                                anchors.bottom: parent.bottom
                                width: parent.width
                                height: Theme.size.stroke
                                color: Theme.glass.divider
                            }

                            FocusRing {
                                visible: header.visualFocus
                                baseRadius: 0
                            }
                        }

                        contentItem: Item {
                            Tile {
                                id: questionTile

                                x: Theme.space.md + Theme.space.xxs
                                anchors.verticalCenter: parent.verticalCenter
                                small: true
                                tone: "slate"
                                iconName: row.modelData.icon
                            }

                            Text {
                                id: questionText

                                anchors.left: questionTile.right
                                anchors.leftMargin: Theme.space.md
                                anchors.right: groupChip.visible ? groupChip.left : chevron.left
                                anchors.rightMargin: Theme.space.md
                                anchors.verticalCenter: parent.verticalCenter
                                textFormat: Text.PlainText
                                text: row.modelData.title ?? ""
                                color: Theme.colors.textPrimary
                                font: Theme.type.helpQuestion.font
                                wrapMode: Text.Wrap
                            }

                            Chip {
                                id: groupChip

                                anchors.right: chevron.left
                                anchors.rightMargin: Theme.space.md
                                anchors.verticalCenter: parent.verticalCenter
                                visible: faq.category < 0
                                text: row.modelData.groupTitle
                            }

                            Icon {
                                id: chevron

                                anchors.right: parent.right
                                anchors.rightMargin: Theme.space.md + Theme.space.xxs
                                anchors.verticalCenter: parent.verticalCenter
                                name: row.open ? "cu" : "cd"
                                color: Theme.colors.textTertiary
                            }
                        }
                    }

                    Item {
                        visible: row.open
                        width: parent.width
                        height: visible ? answer.implicitHeight + Theme.space.md + Theme.space.lg - Theme.space.xxs : 0

                        Rectangle {
                            anchors.fill: parent
                            color: Theme.colors.stateHover
                        }

                        HelpBlocks {
                            id: answer

                            objectName: "helpAnswer"
                            x: Theme.size.helpAnswerIndent
                            y: -Theme.space.xs
                            width: parent.width - x - Theme.space.md - Theme.space.xxs
                            content: row.open ? ({ key: row.modelData.anchor ?? "", blocks: row.modelData.blocks ?? [] })
                                              : ({ key: "", blocks: [] })
                            onLinkActivated: link => faq.linkActivated(link)
                        }
                    }
                }
            }
        }
    }
}
