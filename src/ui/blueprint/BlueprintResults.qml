pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls

T.Popup {
    id: panel

    readonly property PopupFollower follower: PopupFollower {
        target: panel
        dismissible: true
        pressOutside: PopupFollower.Closes
    }

    property var results: []
    property int current: -1
    property int keyCurrent: -1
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
    padding: Theme.size.menuPadding
    modal: false
    dim: false
    focus: true
    closePolicy: T.Popup.CloseOnEscape
    implicitHeight: content.implicitHeight + topPadding + bottomPadding

    onOpened: {
        keyed = false
        keyCurrent = results.length > 0 ? 0 : -1
        current = keyCurrent
    }

    background: PopupSurface {}

    contentItem: Column {
        id: content

        focus: true

        Keys.onDownPressed: {
            panel.keyed = true
            panel.keyCurrent = Math.min(panel.results.length - 1, panel.current + 1)
            panel.current = panel.keyCurrent
        }
        Keys.onUpPressed: {
            panel.keyed = true
            panel.keyCurrent = Math.max(0, panel.current - 1)
            panel.current = panel.keyCurrent
        }
        Keys.onReturnPressed: panel.choose(panel.current)
        Keys.onEnterPressed: panel.choose(panel.current)

        Item {
            width: panel.availableWidth
            height: Theme.size.button

            Row {
                x: Theme.size.menuItemPadding
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.sm

                Text {
                    objectName: "bpResultsTitle"
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: qsTr("Compile results")
                    color: Theme.colors.textPrimary
                    font: Theme.type.label.font
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: panel.results.length > 0
                    textFormat: Text.PlainText
                    text: panel.errors > 0 && panel.warnings > 0
                          ? qsTr("%1 · %2").arg(qsTr("%n error(s)", "", panel.errors)).arg(qsTr("%n warning(s)", "", panel.warnings))
                          : panel.errors > 0 ? qsTr("%n error(s)", "", panel.errors) : qsTr("%n warning(s)", "", panel.warnings)
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                }
            }

            Button {
                objectName: "bpResultsClose"
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                tiny: true
                tone: "ghost"
                iconName: "x"
                description: qsTr("Close")
                toolTip: description
                focusPolicy: Qt.NoFocus
                onClicked: panel.close()
            }
        }

        MenuSeparator {
            width: panel.availableWidth
        }

        ListRow {
            objectName: "bpResultsEmpty"
            width: panel.availableWidth
            visible: panel.results.length === 0
            enabled: false
            iconName: "okc"
            iconColor: Theme.colors.successText
            text: qsTr("No problems")
        }

        Flickable {
            id: scroller

            width: panel.availableWidth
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
                            anchors.fill: parent
                            radius: Theme.radius.md
                            color: (panel.keyed || area.containsMouse) && panel.current === row.index ? Theme.colors.stateSelected
                                   : area.pressed ? Theme.colors.statePress : "transparent"
                        }

                        Icon {
                            id: mark

                            x: Theme.size.menuItemPadding
                            y: Theme.space.sm + (Theme.type.text13.lineHeight - height) / 2
                            name: row.failed ? "xc" : "alert"
                            color: row.failed ? Theme.colors.dangerText : Theme.colors.warningText
                        }

                        Column {
                            id: lines

                            x: mark.x + mark.width + Theme.size.menuGap
                            y: Theme.space.sm
                            width: row.width - x - Theme.size.menuItemPadding
                            spacing: Theme.space.xxs

                            Text {
                                width: parent.width
                                textFormat: Text.PlainText
                                text: String(row.entry.text ?? "")
                                wrapMode: Text.Wrap
                                color: Theme.colors.textPrimary
                                font: Theme.type.text13.font
                            }

                            Text {
                                width: parent.width
                                visible: row.place !== ""
                                textFormat: Text.PlainText
                                text: row.place
                                elide: Text.ElideRight
                                color: Theme.colors.textTertiary
                                font: Theme.type.cap.font
                            }
                        }

                        MouseArea {
                            id: area

                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onContainsMouseChanged: {
                                if (containsMouse)
                                    panel.current = row.index
                                else if (panel.current === row.index)
                                    panel.current = panel.keyCurrent
                            }
                            onClicked: panel.choose(row.index)
                        }
                    }
                }
            }
        }
    }
}
