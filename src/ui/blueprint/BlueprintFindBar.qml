pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls

T.Popup {
    id: bar

    readonly property PopupFollower follower: PopupFollower {
        target: bar
        dismissible: true
        pressOutside: PopupFollower.Closes
    }

    property var search: null
    property var results: []
    property int current: -1

    readonly property string query: field.text.trim()

    signal nodeChosen(string node)
    signal allRequested()

    objectName: "bpFindBar"
    width: Theme.size.bpFind
    padding: Theme.size.menuPadding
    focus: true
    modal: !bar.follower.passesInput
    dim: false
    closePolicy: T.Popup.CloseOnEscape
    implicitHeight: column.implicitHeight + topPadding + bottomPadding

    onOpened: {
        bar.refresh()
        bar.focusField()
    }

    onClosed: {
        bar.results = []
        bar.current = -1
    }

    function focusField() {
        if (!bar.opened)
            return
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

    background: PopupSurface {}

    contentItem: Column {
        id: column

        Row {
            width: column.width
            leftPadding: Theme.space.xxs
            rightPadding: Theme.space.xxs
            topPadding: Theme.space.xxs
            bottomPadding: Theme.space.sm - Theme.space.xxs
            spacing: Theme.space.xs

            SearchField {
                id: field

                objectName: "bpFindField"
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - parent.leftPadding - parent.rightPadding - close.width - parent.spacing
                dense: true
                placeholderText: qsTr("Find a block, a value or a name")
                Accessible.name: qsTr("Find in the blueprint")
                onTextChanged: bar.refresh()
                Keys.onDownPressed: bar.current = Math.min(bar.results.length - 1, bar.current + 1)
                Keys.onUpPressed: bar.current = Math.max(bar.results.length > 0 ? 0 : -1, bar.current - 1)
                Keys.onReturnPressed: bar.choose(bar.current)
                Keys.onEnterPressed: bar.choose(bar.current)
            }

            Button {
                id: close

                objectName: "bpFindClose"
                anchors.verticalCenter: parent.verticalCenter
                tiny: true
                tone: "ghost"
                iconName: "x"
                description: qsTr("Close")
                toolTip: description
                focusPolicy: Qt.NoFocus
                onClicked: bar.close()
            }
        }

        Text {
            objectName: "bpFindEmpty"
            width: column.width
            visible: bar.query !== "" && bar.results.length === 0
            leftPadding: Theme.size.menuItemPadding
            topPadding: Theme.space.sm
            bottomPadding: Theme.space.sm
            textFormat: Text.PlainText
            text: qsTr("No block matches %1").arg(bar.query)
            elide: Text.ElideRight
            color: Theme.colors.textTertiary
            font: Theme.type.cap.font
        }

        ListView {
            id: list

            width: column.width
            height: Math.min(Theme.size.bpPickerList, contentHeight)
            visible: bar.results.length > 0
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
                height: row.detail !== "" ? Theme.size.menuItem + Theme.type.cap.lineHeight : Theme.size.menuItem

                Accessible.role: Accessible.ListItem
                Accessible.name: title + (detail !== "" ? " · " + detail : "") + " · " + page
                Accessible.selected: bar.current === index

                Rectangle {
                    anchors.fill: parent
                    radius: Theme.radius.md
                    color: bar.current === row.index || area.containsMouse ? Theme.colors.stateSelected
                           : area.pressed ? Theme.colors.statePress : "transparent"
                }

                Column {
                    x: Theme.size.menuItemPadding
                    width: pageText.x - x - Theme.space.md
                    anchors.verticalCenter: parent.verticalCenter

                    Text {
                        width: parent.width
                        textFormat: Text.StyledText
                        text: bar.marked(row.title)
                        elide: Text.ElideRight
                        color: Theme.colors.textPrimary
                        font: Theme.type.text13.font
                    }

                    Text {
                        width: parent.width
                        visible: row.detail !== ""
                        textFormat: Text.StyledText
                        text: bar.marked(row.detail)
                        elide: Text.ElideRight
                        color: Theme.colors.textTertiary
                        font: Theme.type.cap.font
                    }
                }

                Text {
                    id: pageText

                    anchors.right: parent.right
                    anchors.rightMargin: Theme.size.menuItemPadding
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, row.width / 3)
                    textFormat: Text.PlainText
                    text: row.page
                    elide: Text.ElideRight
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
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

        Item {
            width: column.width
            height: Theme.space.xs + Theme.size.stroke + Theme.space.sm - Theme.space.xxs + Theme.type.cap.lineHeight
                    + Theme.space.xxs
            visible: bar.query !== ""

            Rectangle {
                y: Theme.space.xs
                width: parent.width
                height: Theme.size.stroke
                color: Theme.glass.divider
            }

            Text {
                objectName: "bpFindCount"
                x: Theme.size.menuItemPadding
                anchors.bottom: parent.bottom
                anchors.bottomMargin: Theme.space.xxs
                textFormat: Text.PlainText
                text: qsTr("%n result(s)", "", bar.results.length)
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }

            Button {
                objectName: "bpFindAll"

                anchors.right: parent.right
                anchors.rightMargin: Theme.size.menuItemPadding - Theme.size.buttonPaddingTiny
                anchors.verticalCenter: parent.verticalCenter
                tiny: true
                tone: "ghost"
                text: qsTr("Find in all blueprints")
                onClicked: bar.allRequested()
            }
        }
    }
}
