pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Effects
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

SettingRow {
    id: row

    property var labels: ({})
    property bool styles: false
    property var order: []
    readonly property var choices: {
        const declared = entry ? entry.choices : []
        if (order.length === 0)
            return declared
        return order.filter(choice => declared.indexOf(choice) >= 0)
                    .concat(declared.filter(choice => order.indexOf(choice) < 0))
    }
    readonly property real cell: (row.width - 2 * row.inset - 2 * Theme.space.sm - 2 * Theme.space.xxs) / 3

    globalText: labels[globalValue] ?? String(globalValue)
    headless: !SettingsCatalog.searching

    component Preview: Item {
        id: preview

        property bool dark: Theme.dark
        property string look: Theme.style

        AmbientBackdrop {
            anchors.fill: parent
            pinnedTime: 0
            dark: preview.dark
            style: preview.look
        }

        Rectangle {
            x: Theme.space.sm + Theme.space.xxs
            y: Theme.space.md
            width: Theme.space.md + Theme.space.xxs
            height: parent.height - 2 * Theme.space.md
            radius: Theme.radius.xs
            color: preview.dark ? Theme.glass.previewRailDark : Theme.glass.previewRailLight
        }

        Rectangle {
            x: Theme.space.x3 - Theme.space.xxs
            y: Theme.space.md
            width: parent.width - x - Theme.space.sm - Theme.space.xxs
            height: parent.height - 2 * Theme.space.md
            radius: Theme.radius.sm
            color: preview.dark ? Theme.glass.previewPanelDark : Theme.glass.previewPanelLight
        }
    }

    SegmentedControl {
        visible: SettingsCatalog.searching
        small: true
        model: row.choices.map(choice => row.labels[choice] ?? choice)
        currentIndex: row.choices.indexOf(row.value)
        Accessible.name: row.title
        onActivated: index => row.commit(row.choices[index])
    }

    Row {
        id: cards

        visible: !SettingsCatalog.searching
        Layout.fillWidth: true
        spacing: Theme.space.sm + Theme.space.xxs

        Repeater {
            model: row.choices

            delegate: T.AbstractButton {
                id: card

                required property string modelData
                readonly property bool selected: row.value === modelData

                width: row.cell
                height: Theme.size.themePreview + nameRow.height
                hoverEnabled: true
                focusPolicy: Qt.StrongFocus
                checked: selected
                Accessible.role: Accessible.RadioButton
                Accessible.name: row.labels[modelData] ?? modelData
                Accessible.selectable: true
                Accessible.checked: checked
                onClicked: row.commit(modelData)

                background: Item {
                    Shadows {
                        anchors.fill: parent
                        visible: !card.selected
                        radius: Theme.radius.lg
                        specs: Theme.glass.cardShadow
                    }

                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: card.selected ? -Theme.size.focusRing : -Theme.size.stroke
                        radius: Theme.radius.lg - anchors.margins
                        color: "transparent"
                        border.width: card.selected ? Theme.size.focusRing : Theme.size.stroke
                        border.color: card.selected ? Theme.colors.accent
                                                    : card.hovered ? Theme.colors.strokeStrong : Theme.colors.strokeDefault
                    }

                    FocusRing {
                        visible: card.visualFocus
                        baseRadius: Theme.radius.lg
                    }
                }

                contentItem: Item {
                    Item {
                        id: face

                        anchors.fill: parent
                        layer.enabled: true
                        layer.effect: MultiEffect {
                            maskEnabled: true
                            maskSource: faceMask
                        }

                        Preview {
                            width: parent.width
                            height: Theme.size.themePreview
                            dark: row.styles ? Theme.dark : card.modelData !== "light"
                            look: row.styles ? card.modelData : Theme.style
                        }

                        Item {
                            visible: !row.styles && card.modelData === "system"
                            x: parent.width / 2
                            width: parent.width / 2
                            height: Theme.size.themePreview
                            clip: true

                            Preview {
                                x: -parent.x
                                width: face.width
                                height: parent.height
                                dark: false
                            }
                        }
                    }

                    Rectangle {
                        id: faceMask

                        anchors.fill: parent
                        visible: false
                        layer.enabled: true
                        radius: Theme.radius.lg
                    }

                    Row {
                        id: nameRow

                        y: Theme.size.themePreview
                        height: Theme.space.sm + Theme.type.small.lineHeight + Theme.space.sm
                        leftPadding: Theme.space.sm + Theme.space.xxs
                        spacing: Theme.space.sm - Theme.space.xxs

                        Icon {
                            id: themeCheck

                            anchors.verticalCenter: parent.verticalCenter
                            visible: card.selected
                            name: "check"
                            color: Theme.colors.accentText
                        }

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.max(0, Math.min(implicitWidth, face.width - 2 * nameRow.leftPadding
                                                        - (themeCheck.visible ? themeCheck.width + nameRow.spacing : 0)))
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            text: row.labels[card.modelData] ?? card.modelData
                            color: Theme.colors.textPrimary
                            font: Theme.type.small.font
                        }
                    }
                }
            }
        }
    }
}
