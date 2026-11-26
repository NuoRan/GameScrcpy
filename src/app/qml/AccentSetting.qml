pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

SettingRow {
    id: row

    property var labels: ({})
    readonly property var choices: entry ? entry.choices : []
    readonly property int currentIndex: choices.indexOf(value)

    globalText: labels[globalValue] ?? String(globalValue)

    function select(index: int) {
        const choice = Math.max(0, Math.min(index, choices.length - 1))
        if (choice !== currentIndex)
            commit(choices[choice])
    }

    T.Control {
        id: swatches

        focusPolicy: Qt.StrongFocus
        implicitWidth: implicitContentWidth
        implicitHeight: implicitContentHeight
        Accessible.role: Accessible.Grouping
        Accessible.name: row.title
        Keys.onLeftPressed: row.select(row.currentIndex - 1)
        Keys.onRightPressed: row.select(row.currentIndex + 1)

        contentItem: Row {
            spacing: Theme.space.sm

            Repeater {
                model: row.choices

                delegate: T.AbstractButton {
                    id: swatch

                    required property string modelData
                    required property int index
                    readonly property bool selected: index === row.currentIndex

                    implicitWidth: Theme.size.swatch
                    implicitHeight: implicitWidth
                    focusPolicy: Qt.NoFocus
                    hoverEnabled: true
                    checked: selected
                    Accessible.role: Accessible.RadioButton
                    Accessible.name: row.labels[modelData] ?? modelData
                    Accessible.selectable: true
                    Accessible.checked: checked
                    onClicked: row.select(index)

                    background: Item {
                        Rectangle {
                            anchors.centerIn: parent
                            width: Theme.size.swatch + 2 * Theme.size.focusRing + 2 * Theme.size.focusRing
                            height: width
                            radius: width / 2
                            visible: swatch.selected || swatch.hovered
                            color: "transparent"
                            border.width: Theme.size.focusRing
                            border.color: swatch.selected ? Theme.colors.accent : Theme.colors.strokeStrong
                        }

                        Rectangle {
                            anchors.centerIn: parent
                            width: Theme.size.swatch
                            height: width
                            radius: width / 2
                            color: Theme.accentChoices[swatch.modelData]
                            border.width: Theme.size.stroke
                            border.color: Theme.colors.strokeDefault
                        }

                        FocusRing {
                            visible: swatches.visualFocus && swatch.selected
                            anchors.margins: 0
                            baseRadius: width / 2
                        }
                    }

                    Tooltip {
                        text: swatch.Accessible.name
                        wanted: swatch.hovered
                    }
                }
            }
        }
    }
}
