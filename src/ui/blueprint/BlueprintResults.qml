pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls

T.Popup {
    id: panel

    property var results: []
    property int current: -1
    property bool keyed: false

    readonly property int errors: results.filter(entry => (entry.severity ?? "") === "error").length
    readonly property int warnings: results.length - errors

    signal nodeChosen(string node)

    function choose(index: int) {
        if (index < 0 || index >= results.length)
            return
        const node = String(results[index].node ?? "")
        close()
        if (node !== "")
            nodeChosen(node)
    }

    objectName: "bpResults"
    width: Theme.size.dialogWidth
    padding: 0
    modal: false
    dim: false
    focus: true
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
    implicitHeight: content.implicitHeight

    onOpened: {
        keyed = false
        current = results.length > 0 ? 0 : -1
    }

    background: PopupSurface {}

    contentItem: Column {
        id: content

        focus: true

        Keys.onDownPressed: {
            panel.keyed = true
            panel.current = Math.min(panel.results.length - 1, panel.current + 1)
        }
        Keys.onUpPressed: {
            panel.keyed = true
            panel.current = Math.max(0, panel.current - 1)
        }
        Keys.onReturnPressed: panel.choose(panel.current)
        Keys.onEnterPressed: panel.choose(panel.current)

        Item {
            width: panel.width
            height: Theme.size.toolbar

            Row {
                x: Theme.space.lg
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.sm

                Text {
                    objectName: "bpResultsTitle"
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: qsTr("Compile results")
                    color: Theme.colors.textPrimary
                    font.pixelSize: Theme.type.label.size
                    font.weight: Font.DemiBold
                }

                Text {
                    id: counts

                    anchors.verticalCenter: parent.verticalCenter
                    visible: panel.results.length > 0
                    textFormat: Text.PlainText
                    text: panel.errors > 0 && panel.warnings > 0
                          ? qsTr("%1 · %2").arg(qsTr("%n error(s)", "", panel.errors)).arg(qsTr("%n warning(s)", "", panel.warnings))
                          : panel.errors > 0 ? qsTr("%n error(s)", "", panel.errors) : qsTr("%n warning(s)", "", panel.warnings)
                    color: Theme.colors.textTertiary
                    font.pixelSize: Theme.type.caption.size
                }
            }

            Button {
                objectName: "bpResultsClose"
                anchors.right: parent.right
                anchors.rightMargin: Theme.space.sm
                anchors.verticalCenter: parent.verticalCenter
                small: true
                tone: "ghost"
                iconName: "x"
                description: qsTr("Close")
                focusPolicy: Qt.NoFocus
                onClicked: panel.close()
            }
        }

        Rectangle {
            width: panel.width
            height: Theme.size.stroke
            color: Theme.colors.strokeSubtle
        }

        Row {
            objectName: "bpResultsEmpty"
            x: Theme.space.lg
            height: Theme.size.toolbar
            visible: panel.results.length === 0
            spacing: Theme.space.sm

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                name: "circle-check"
                size: Theme.size.iconSmall
                color: Theme.colors.successText
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: qsTr("No problems")
                color: Theme.colors.textSecondary
                font.pixelSize: Theme.type.label.size
            }
        }

        Flickable {
            id: scroller

            width: panel.width
            height: Math.min(Theme.size.bpPickerList, list.implicitHeight)
            visible: panel.results.length > 0
            contentHeight: list.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            interactive: contentHeight > height
            clip: true

            T.ScrollBar.vertical: ScrollBar {}

            Column {
                id: list

                width: scroller.width
                topPadding: Theme.space.xs
                bottomPadding: Theme.space.xs

                Repeater {
                    model: panel.results.length

                    delegate: Item {
                        id: row

                        required property int index
                        readonly property var entry: panel.results[index] ?? ({})
                        readonly property bool failed: String(entry.severity ?? "") === "error"
                        readonly property string place: [String(entry.pageTitle ?? ""), String(entry.title ?? "")]
                                                        .filter(part => part !== "").join(" · ")

                        objectName: "bpResult_" + index
                        width: list.width
                        height: lines.implicitHeight + 2 * Theme.space.sm

                        Accessible.role: Accessible.ListItem
                        Accessible.name: String(entry.text ?? "") + (place !== "" ? " · " + place : "")

                        Rectangle {
                            x: Theme.space.xs
                            width: parent.width - 2 * Theme.space.xs
                            height: parent.height
                            radius: Theme.radius.sm
                            color: panel.keyed && panel.current === row.index ? Theme.colors.accentSubtle
                                   : area.pressed ? Theme.colors.statePress
                                   : area.containsMouse ? Theme.colors.stateHover : "transparent"
                        }

                        Icon {
                            id: mark

                            x: Theme.space.lg
                            y: Theme.space.sm + (Theme.type.label.lineHeight - height) / 2
                            name: row.failed ? "circle-x" : "triangle-alert"
                            size: Theme.size.iconSmall
                            color: row.failed ? Theme.colors.dangerText : Theme.colors.warningText
                        }

                        Column {
                            id: lines

                            x: mark.x + mark.width + Theme.space.sm
                            y: Theme.space.sm
                            width: row.width - x - Theme.space.lg
                            spacing: Theme.space.xxs

                            Text {
                                width: parent.width
                                textFormat: Text.PlainText
                                text: String(row.entry.text ?? "")
                                wrapMode: Text.Wrap
                                color: Theme.colors.textPrimary
                                font.pixelSize: Theme.type.label.size
                                lineHeight: Theme.type.label.lineHeight
                                lineHeightMode: Text.FixedHeight
                            }

                            Text {
                                width: parent.width
                                visible: row.place !== ""
                                textFormat: Text.PlainText
                                text: row.place
                                elide: Text.ElideRight
                                color: Theme.colors.textTertiary
                                font.pixelSize: Theme.type.caption.size
                            }
                        }

                        MouseArea {
                            id: area

                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: panel.choose(row.index)
                        }
                    }
                }
            }
        }
    }
}
