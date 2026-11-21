pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls

Rectangle {
    id: bar

    property var search: null
    property var results: []
    property int current: -1

    signal nodeChosen(string node)
    signal allRequested()
    signal closed()

    function focusField() {
        field.forceActiveFocus(Qt.PopupFocusReason)
    }

    function refresh() {
        const ask = bar.search
        let found = []
        if (field.text !== "" && typeof ask === "function") {
            const answer = ask(field.text)
            for (let index = 0; index < (answer?.length ?? 0); ++index)
                found.push(answer[index])
        }
        results = found
        current = found.length > 0 ? 0 : -1
    }

    function choose(index: int) {
        if (index < 0 || index >= results.length)
            return
        const node = results[index].node ?? ""
        if (node !== "")
            bar.nodeChosen(node)
    }

    objectName: "bpFindBar"
    width: Theme.size.dialogWidth
    height: column.implicitHeight + 2 * Theme.space.xs
    radius: Theme.radius.lg
    color: Theme.colors.bgElevated
    border.width: Theme.size.stroke
    border.color: Theme.colors.strokeDefault

    Rectangle {
        anchors.fill: parent
        anchors.margins: Theme.size.focusRing
        radius: parent.radius - Theme.size.focusRing
        color: "transparent"
        border.width: Theme.size.stroke
        border.color: Theme.colors.accentEdge
        visible: field.activeFocus
    }

    Column {
        id: column

        x: Theme.space.xs
        y: Theme.space.xs
        width: parent.width - 2 * x
        spacing: Theme.space.xs

        Row {
            width: parent.width
            spacing: Theme.space.xs

            SearchField {
                id: field

                objectName: "bpFindField"
                width: parent.width - close.width - all.width - 2 * parent.spacing
                placeholderText: qsTr("Find a block, a value or a name")
                Accessible.name: qsTr("Find in the blueprint")
                onTextChanged: bar.refresh()
                Keys.onEscapePressed: bar.closed()
                Keys.onDownPressed: {
                    if (bar.results.length > 0)
                        bar.current = Math.min(bar.results.length - 1, bar.current + 1)
                }
                Keys.onUpPressed: bar.current = Math.max(0, bar.current - 1)
                Keys.onReturnPressed: bar.choose(bar.current)
                Keys.onEnterPressed: bar.choose(bar.current)
            }

            Button {
                id: all

                objectName: "bpFindAll"
                tone: "ghost"
                small: true
                text: qsTr("All blueprints")
                Accessible.name: qsTr("Find in all blueprints")
                focusPolicy: Qt.NoFocus
                onClicked: bar.allRequested()
            }

            Button {
                id: close

                objectName: "bpFindClose"
                tone: "ghost"
                small: true
                iconName: "x"
                description: qsTr("Close")
                focusPolicy: Qt.NoFocus
                onClicked: bar.closed()
            }
        }

        Text {
            objectName: "bpFindEmpty"
            width: parent.width
            visible: field.text !== "" && bar.results.length === 0
            topPadding: Theme.space.xs
            bottomPadding: Theme.space.xs
            textFormat: Text.PlainText
            text: qsTr("No matches")
            color: Theme.colors.textTertiary
            font.pixelSize: Theme.type.caption.size
        }

        Repeater {
            model: bar.results

            delegate: Item {
                id: row

                required property var modelData
                required property int index
                readonly property bool selected: bar.current === row.index

                objectName: "bpFindResult_" + index
                width: column.width
                height: rowText.implicitHeight + 2 * Theme.space.xs

                Accessible.role: Accessible.ListItem
                Accessible.name: (row.modelData.title ?? "") + " · " + (row.modelData.text ?? "")

                Rectangle {
                    anchors.fill: parent
                    radius: Theme.radius.sm
                    color: row.selected ? Theme.colors.statePress
                                        : rowArea.containsMouse ? Theme.colors.stateHover : "transparent"
                }

                MouseArea {
                    id: rowArea

                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onContainsMouseChanged: {
                        if (rowArea.containsMouse)
                            bar.current = row.index
                    }
                    onClicked: bar.choose(row.index)
                }

                Column {
                    id: rowText

                    x: Theme.space.sm
                    y: Theme.space.xs
                    width: parent.width - 2 * x
                    spacing: Theme.space.xxs

                    Text {
                        width: parent.width
                        textFormat: Text.PlainText
                        text: (row.modelData.title ?? "") !== "" ? row.modelData.title
                                                                 : (row.modelData.page ?? "")
                        elide: Text.ElideRight
                        color: Theme.colors.textPrimary
                        font.pixelSize: Theme.type.caption.size
                        font.weight: Font.Medium
                    }

                    Text {
                        width: parent.width
                        textFormat: Text.PlainText
                        text: row.modelData.text ?? ""
                        visible: text !== ""
                        elide: Text.ElideRight
                        color: Theme.colors.textTertiary
                        font.pixelSize: Theme.type.micro.size
                    }
                }
            }
        }
    }

    Component.onCompleted: bar.refresh()
}
