pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls

FocusScope {
    id: panel

    property var references: ({})
    property int current: -1
    property bool keyed: false

    readonly property var rows: references.rows ?? []
    readonly property int found: references.count ?? rows.length
    readonly property string name: references.name ?? ""
    readonly property bool profile: (references.scope ?? "blueprint") === "profile"
    readonly property bool textMode: (references.mode ?? "") === "text"
    readonly property string query: references.query ?? ""
    readonly property bool wide: profile || textMode
    readonly property bool searched: textMode ? query !== ""
                                              : String(references.what ?? "") !== "" || rows.length > 0
    readonly property var lines: {
        const made = []
        let last = ""
        for (let index = 0; index < rows.length; ++index) {
            const row = rows[index]
            const group = (wide ? String(row.file ?? "") : "") + "\n" + String(row.page ?? "")
            if (group !== last) {
                last = group
                const page = String(row.pageTitle ?? row.page ?? "")
                made.push({ heading: true, text: wide ? qsTr("%1 · %2").arg(String(row.fileName ?? row.file ?? "")).arg(page)
                                                      : page })
            }
            made.push({ heading: false, row: index })
        }
        return made
    }

    signal scopeChosen(bool whole)
    signal rowChosen(string file, string page, string node)
    signal textSearched(string query)
    signal closed()

    property bool ready: false

    objectName: "blueprintReferences"

    Accessible.role: Accessible.Pane
    Accessible.name: title.text !== "" ? title.text : emptyState.text

    onVisibleChanged: {
        if (ready && visible)
            Qt.callLater(() => {
                if (panel.visible && panel.textMode)
                    panel.focusSearch()
            })
    }

    Component.onCompleted: {
        ready = true
        sync()
    }

    onReferencesChanged: sync()

    function sync() {
        current = rows.length > 0 ? 0 : -1
        if (textMode && search.text !== query)
            search.text = query
    }

    function focusSearch() {
        if (textMode) {
            search.forceActiveFocus(Qt.ShortcutFocusReason)
            search.selectAll()
        } else {
            panel.forceActiveFocus()
        }
    }

    function step(by: int) {
        keyed = true
        current = Math.max(rows.length > 0 ? 0 : -1, Math.min(rows.length - 1, current + by))
    }

    function open(index: int) {
        if (index < 0 || index >= rows.length)
            return
        current = index
        const row = rows[index]
        rowChosen(String(row.file ?? ""), String(row.page ?? ""), String(row.node ?? ""))
    }

    Keys.onDownPressed: step(1)
    Keys.onUpPressed: step(-1)
    Keys.onReturnPressed: open(current)
    Keys.onEnterPressed: open(current)
    Keys.onEscapePressed: closed()

    Item {
        id: head

        width: panel.width
        height: Theme.size.control + Theme.space.sm

        Row {
            x: Theme.space.lg
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.sm

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                visible: !panel.textMode
                name: "search"
                size: Theme.size.iconSmall
                color: Theme.colors.textTertiary
            }

            SearchField {
                id: search

                objectName: "referencesSearch"
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.size.captureField
                visible: panel.textMode
                placeholderText: qsTr("Find a title, a note or a name in every blueprint")
                Accessible.name: qsTr("Find in all blueprints")
                onTextChanged: {
                    if (panel.textMode && text !== panel.query)
                        panel.textSearched(text)
                }
                Keys.onDownPressed: panel.step(1)
                Keys.onUpPressed: panel.step(-1)
                Keys.onReturnPressed: panel.open(panel.current)
                Keys.onEnterPressed: panel.open(panel.current)
                Keys.onEscapePressed: panel.closed()
            }

            Text {
                id: title

                objectName: "referencesTitle"
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: {
                    if (panel.textMode)
                        return panel.query === "" ? "" : panel.found > 0
                               ? qsTr("%n block(s) match %1", "", panel.found).arg(panel.query)
                               : qsTr("No block matches %1").arg(panel.query)
                    if (!panel.searched)
                        return ""
                    return panel.found > 0 ? qsTr("%n reference(s) to %1", "", panel.found).arg(panel.name)
                                           : qsTr("No references to %1").arg(panel.name)
                }
                color: panel.textMode ? Theme.colors.textTertiary : Theme.colors.textPrimary
                font.pixelSize: panel.textMode ? Theme.type.caption.size : Theme.type.label.size
                font.weight: panel.textMode ? Font.Normal : Font.DemiBold
            }
        }

        Row {
            anchors.right: parent.right
            anchors.rightMargin: Theme.space.sm
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.sm

            SegmentedControl {
                objectName: "referencesScope"
                anchors.verticalCenter: parent.verticalCenter
                visible: !panel.textMode
                model: [qsTr("This blueprint"), qsTr("Whole profile")]
                currentIndex: panel.profile ? 1 : 0
                Accessible.name: panel.profile ? qsTr("Whole profile") : qsTr("This blueprint")
                onActivated: index => panel.scopeChosen(index === 1)
            }

            Button {
                objectName: "referencesClose"
                anchors.verticalCenter: parent.verticalCenter
                small: true
                tone: "ghost"
                iconName: "x"
                description: qsTr("Close")
                focusPolicy: Qt.NoFocus
                onClicked: panel.closed()
            }
        }

        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: Theme.size.stroke
            color: Theme.colors.strokeSubtle
        }
    }

    ListView {
        id: list

        y: head.height
        width: panel.width
        height: panel.height - head.height
        topMargin: Theme.space.xs
        bottomMargin: Theme.space.xs
        model: panel.lines.length
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        T.ScrollBar.vertical: ScrollBar {}

        delegate: Item {
            id: line

            required property int index
            readonly property var entry: panel.lines[index] ?? ({ heading: true, text: "" })
            readonly property var row: entry.heading ? ({}) : (panel.rows[entry.row] ?? ({}))
            readonly property bool chosen: !entry.heading && panel.keyed && panel.current === entry.row

            objectName: entry.heading ? "blueprintReferenceGroup" : "blueprintReferenceRow"
            width: list.width
            height: entry.heading ? Theme.size.bpSection : Theme.size.bpItem

            Accessible.role: entry.heading ? Accessible.Heading : Accessible.ListItem
            Accessible.name: entry.heading ? String(entry.text ?? "")
                                           : String(row.title ?? "") + (String(row.detail ?? "") !== ""
                                                                         ? " · " + String(row.detail) : "")
            Accessible.selected: chosen

            Rectangle {
                x: Theme.space.xs
                width: parent.width - 2 * Theme.space.xs
                height: parent.height
                radius: Theme.radius.sm
                visible: !line.entry.heading
                color: line.chosen ? Theme.colors.accentSubtle
                       : area.pressed ? Theme.colors.statePress
                       : area.containsMouse ? Theme.colors.stateHover : "transparent"
            }

            Row {
                x: Theme.space.lg
                anchors.verticalCenter: parent.verticalCenter
                visible: line.entry.heading
                spacing: Theme.space.xs

                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    name: "doc-page"
                    size: Theme.size.iconSmall
                    color: Theme.colors.textTertiary
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: String(line.entry.text ?? "")
                    color: Theme.colors.textTertiary
                    font.pixelSize: Theme.type.micro.size
                    font.weight: Theme.type.micro.weight
                }
            }

            Row {
                x: Theme.space.lg + Theme.space.xl
                width: parent.width - x - Theme.space.lg
                anchors.verticalCenter: parent.verticalCenter
                visible: !line.entry.heading
                spacing: Theme.space.sm

                Text {
                    id: rowTitle

                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, parent.width)
                    textFormat: Text.PlainText
                    text: String(line.row.title ?? "")
                    elide: Text.ElideRight
                    color: Theme.colors.textPrimary
                    font.pixelSize: Theme.type.label.size
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.max(0, parent.width - rowTitle.width - parent.spacing)
                    textFormat: Text.PlainText
                    text: String(line.row.detail ?? "")
                    elide: Text.ElideRight
                    color: Theme.colors.textTertiary
                    font.pixelSize: Theme.type.caption.size
                }
            }

            MouseArea {
                id: area

                anchors.fill: parent
                enabled: !line.entry.heading
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onContainsMouseChanged: {
                    if (containsMouse)
                        panel.keyed = false
                }
                onClicked: panel.open(line.entry.row)
            }
        }
    }

    Text {
        id: emptyState

        objectName: "referencesEmpty"
        anchors.centerIn: list
        width: Math.min(implicitWidth, list.width - 2 * Theme.space.lg)
        visible: panel.rows.length === 0
        textFormat: Text.PlainText
        text: {
            if (panel.textMode)
                return panel.query === "" ? qsTr("Type to find a block in every blueprint of this profile")
                                          : qsTr("Nothing in this profile matches %1").arg(panel.query)
            if (!panel.searched)
                return qsTr("Nothing searched yet")
            return panel.profile ? qsTr("Nothing in this profile uses %1").arg(panel.name)
                                 : qsTr("Nothing in this blueprint uses %1").arg(panel.name)
        }
        elide: Text.ElideRight
        horizontalAlignment: Text.AlignHCenter
        color: Theme.colors.textTertiary
        font.pixelSize: Theme.type.caption.size
    }
}
