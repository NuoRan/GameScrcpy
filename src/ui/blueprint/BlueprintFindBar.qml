pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls

Item {
    id: bar

    property var search: null
    property var results: []
    property int current: -1

    readonly property string query: field.text.trim()

    property bool ready: false
    property bool shown: false

    signal nodeChosen(string node)
    signal allRequested()
    signal closed()

    objectName: "bpFindBar"
    width: Theme.size.bpFind
    implicitHeight: column.implicitHeight

    Accessible.role: Accessible.Pane
    Accessible.name: qsTr("Find in the blueprint")

    onVisibleChanged: {
        if (!ready)
            return
        if (visible && !shown)
            Qt.callLater(bar.focusField)
        shown = visible
    }

    Component.onCompleted: {
        shown = visible
        ready = true
    }

    function focusField() {
        field.forceActiveFocus(Qt.ShortcutFocusReason)
        field.selectAll()
    }

    function refresh() {
        const ask = bar.search
        const wanted = field.text.trim()
        results = wanted !== "" && typeof ask === "function" ? (ask(wanted) ?? []) : []
        current = results.length > 0 ? 0 : -1
    }

    function choose(index: int) {
        if (index >= 0 && index < results.length)
            nodeChosen(String(results[index].node ?? ""))
    }

    function marked(text: string): string {
        const escape = value => value.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
        const at = query === "" ? -1 : text.toLowerCase().indexOf(query.toLowerCase())
        if (at < 0)
            return escape(text)
        return escape(text.substring(0, at)) + "<font color=\"" + Theme.colors.accentText + "\">"
               + escape(text.substring(at, at + query.length)) + "</font>" + escape(text.substring(at + query.length))
    }

    PopupSurface {
        anchors.fill: column
    }

    Column {
        id: column

        width: bar.width

        Item {
            width: column.width
            height: Theme.size.control + 2 * Theme.space.sm

            SearchField {
                id: field

                objectName: "bpFindField"
                x: Theme.space.sm
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - x - close.width - 2 * Theme.space.sm
                placeholderText: qsTr("Find a block, a value or a name")
                Accessible.name: qsTr("Find in the blueprint")
                onTextChanged: bar.refresh()
                Keys.onDownPressed: bar.current = Math.min(bar.results.length - 1, bar.current + 1)
                Keys.onUpPressed: bar.current = Math.max(bar.results.length > 0 ? 0 : -1, bar.current - 1)
                Keys.onReturnPressed: bar.choose(bar.current)
                Keys.onEnterPressed: bar.choose(bar.current)
                Keys.onEscapePressed: bar.closed()
            }

            Button {
                id: close

                objectName: "bpFindClose"
                anchors.right: parent.right
                anchors.rightMargin: Theme.space.sm
                anchors.verticalCenter: parent.verticalCenter
                small: true
                tone: "ghost"
                iconName: "x"
                description: qsTr("Close")
                focusPolicy: Qt.NoFocus
                onClicked: bar.closed()
            }
        }

        Rectangle {
            width: column.width
            height: Theme.size.stroke
            visible: bar.query !== ""
            color: Theme.colors.strokeSubtle
        }

        Text {
            objectName: "bpFindEmpty"
            width: column.width
            visible: bar.query !== "" && bar.results.length === 0
            leftPadding: Theme.space.lg
            topPadding: Theme.space.md
            bottomPadding: Theme.space.md
            textFormat: Text.PlainText
            text: qsTr("No block matches %1").arg(bar.query)
            elide: Text.ElideRight
            color: Theme.colors.textTertiary
            font.pixelSize: Theme.type.caption.size
        }

        ListView {
            id: list

            width: column.width
            height: Math.min(Theme.size.bpPickerList, contentHeight)
            visible: bar.results.length > 0
            topMargin: Theme.space.xs
            bottomMargin: Theme.space.xs
            model: bar.results.length
            currentIndex: bar.current
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            highlightFollowsCurrentItem: false

            T.ScrollBar.vertical: ScrollBar {}

            delegate: Item {
                id: row

                required property int index
                readonly property var entry: bar.results[index] ?? ({})
                readonly property string title: String(entry.title ?? "")
                readonly property string detail: String(entry.text ?? "") !== title ? String(entry.text ?? "") : ""
                readonly property string page: String(entry.pageTitle ?? "") !== "" ? String(entry.pageTitle)
                                                                                    : String(entry.page ?? "")

                objectName: "bpFindResult_" + index
                width: list.width
                height: Theme.size.paletteRow

                Accessible.role: Accessible.ListItem
                Accessible.name: title + (detail !== "" ? " · " + detail : "") + " · " + page
                Accessible.selected: bar.current === index

                Rectangle {
                    x: Theme.space.xs
                    width: parent.width - 2 * Theme.space.xs
                    height: parent.height
                    radius: Theme.radius.sm
                    color: bar.current === row.index ? Theme.colors.accentSubtle
                           : area.pressed ? Theme.colors.statePress
                           : area.containsMouse ? Theme.colors.stateHover : "transparent"
                }

                Column {
                    x: Theme.space.lg
                    width: pageText.x - x - Theme.space.md
                    anchors.verticalCenter: parent.verticalCenter

                    Text {
                        width: parent.width
                        textFormat: Text.StyledText
                        text: bar.marked(row.title)
                        elide: Text.ElideRight
                        color: Theme.colors.textPrimary
                        font.pixelSize: Theme.type.label.size
                    }

                    Text {
                        width: parent.width
                        visible: row.detail !== ""
                        textFormat: Text.StyledText
                        text: bar.marked(row.detail)
                        elide: Text.ElideRight
                        color: Theme.colors.textTertiary
                        font.pixelSize: Theme.type.caption.size
                    }
                }

                Text {
                    id: pageText

                    anchors.right: parent.right
                    anchors.rightMargin: Theme.space.lg
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, row.width / 3)
                    textFormat: Text.PlainText
                    text: row.page
                    elide: Text.ElideRight
                    color: Theme.colors.textTertiary
                    font.pixelSize: Theme.type.caption.size
                }

                MouseArea {
                    id: area

                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        bar.current = row.index
                        bar.choose(row.index)
                    }
                }
            }

            onCurrentIndexChanged: positionViewAtIndex(currentIndex, ListView.Contain)
        }

        Rectangle {
            width: column.width
            height: Theme.size.stroke
            visible: bar.query !== ""
            color: Theme.colors.strokeSubtle
        }

        Item {
            width: column.width
            height: Theme.size.control + Theme.space.sm
            visible: bar.query !== ""

            Text {
                objectName: "bpFindCount"
                x: Theme.space.lg
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: qsTr("%n result(s)", "", bar.results.length)
                color: Theme.colors.textTertiary
                font.pixelSize: Theme.type.caption.size
            }

            Button {
                objectName: "bpFindAll"
                anchors.right: parent.right
                anchors.rightMargin: Theme.space.sm
                anchors.verticalCenter: parent.verticalCenter
                small: true
                tone: "ghost"
                iconName: "search"
                text: qsTr("Find in all blueprints")
                focusPolicy: Qt.NoFocus
                onClicked: bar.allRequested()
            }
        }
    }
}
