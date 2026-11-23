pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls

Item {
    id: strip

    property var pages: []
    property var crumbs: []
    property string current: ""
    property string parentTitle: ""
    property string renaming: ""
    readonly property bool nested: (crumbs ?? []).length > 1
    readonly property var renamingPage: {
        if (strip.renaming === "")
            return null
        const key = strip.renaming.substring(5)
        return (strip.pages ?? []).find(page => String(page.key ?? "") === key) ?? null
    }
    property var tabRects: new Map()
    property bool renameScrolled: false

    signal pageChosen(string key)
    signal crumbChosen(string key)
    signal parentChosen()
    signal pageRenamed(string key, string name)
    signal pageDeleted(string key)

    objectName: "bpPages"
    implicitWidth: Theme.size.workbenchCode
    implicitHeight: Theme.size.tab + (nested ? Theme.size.bpCrumb : 0)

    Accessible.role: Accessible.PageTabList

    function canEditPage(page: var): bool {
        return String(page.kind ?? "") === "events"
    }

    function startRename(page: var) {
        if (!strip.canEditPage(page))
            return
        strip.renaming = "page:" + String(page.key ?? "")
    }

    function finishRename(page: var, name: string) {
        if (strip.renaming === "")
            return
        strip.renaming = ""
        if (page === null)
            return
        const typed = name.trim()
        if (typed !== "" && typed !== String(page.title ?? ""))
            strip.pageRenamed(String(page.key ?? ""), typed)
    }

    function openPageMenu(page: var, at: point) {
        if (!strip.canEditPage(page))
            return
        pageMenu.page = page
        pageMenu.popup(at.x, at.y)
    }

    function renameAnchor(item: Item): rect {
        const spot = item.mapToItem(strip, 0, 0)
        return Qt.rect(Math.round(spot.x), Math.round(spot.y), Math.round(item.width), Math.round(item.height))
    }

    function noteTab(key: string, item: Item) {
        tabRects.set(key, strip.renameAnchor(item))
        if (strip.renaming === "page:" + key)
            strip.settleRename()
    }

    function forgetTab(key: string) {
        tabRects.delete(key)
    }

    function settleRename() {
        const page = strip.renamingPage
        if (page === null) {
            renameField.visible = false
            return
        }
        const key = String(page.key ?? "")
        let spot = tabRects.get(key)
        if (spot === undefined && !strip.renameScrolled) {
            const index = (strip.pages ?? []).findIndex(entry => String(entry.key ?? "") === key)
            if (index >= 0) {
                strip.renameScrolled = true
                tabs.positionViewAtIndex(index, ListView.Contain)
                spot = tabRects.get(key)
            }
        }
        if (spot === undefined) {
            renameField.visible = false
            return
        }
        renameField.width = Math.max(Theme.size.bpTabRename, spot.width - Theme.space.xs)
        renameField.x = Math.max(0, Math.min(spot.x, tabs.width - renameField.width))
        renameField.y = spot.y + (spot.height - renameField.height) / 2
        if (!renameField.visible) {
            renameField.text = String(page.title ?? "")
            renameField.visible = true
            renameField.forceActiveFocus()
            renameField.selectAll()
        }
    }

    onRenamingChanged: {
        strip.renameScrolled = false
        if (strip.renaming === "") {
            renameField.visible = false
            renameField.text = ""
            return
        }
        strip.settleRename()
    }

    ListModel {
        id: tabRows

        function reloadPages() {
            const list = strip.pages ?? []
            const count = typeof list.length === "number" ? list.length : 0
            while (tabRows.count > count)
                tabRows.remove(tabRows.count - 1)
            for (let index = 0; index < count; ++index) {
                const page = list[index] ?? ({})
                const row = { key: String(page.key ?? ""), title: String(page.title ?? ""),
                              pageIcon: String(page.icon ?? ""), kind: String(page.kind ?? "") }
                if (index >= tabRows.count) {
                    tabRows.append(row)
                    continue
                }
                const old = tabRows.get(index)
                if (old.key !== row.key || old.title !== row.title || old.pageIcon !== row.pageIcon
                        || old.kind !== row.kind)
                    tabRows.set(index, row)
            }
        }
    }

    onPagesChanged: tabRows.reloadPages()
    Component.onCompleted: tabRows.reloadPages()

    ListView {
        id: tabs

        width: parent.width - (parentLink.visible ? parentLink.width + Theme.space.md : 0)
        height: Theme.size.tab
        orientation: ListView.Horizontal
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        model: tabRows

        onContentXChanged: {
            if (strip.renaming !== "")
                strip.settleRename()
        }

        delegate: T.AbstractButton {
            id: tab

            required property string key
            required property string title
            required property string pageIcon
            required property string kind
            readonly property var page: ({ key: key, title: title, icon: pageIcon, kind: kind })
            readonly property bool selected: key === strip.current
            readonly property bool renamingHere: strip.renaming !== "" && strip.renaming === "page:" + key

            objectName: "bpPage_" + key
            height: tabs.height
            implicitWidth: Math.max(label.implicitWidth, tab.renamingHere ? Theme.size.bpTabRename : 0)
                           + 2 * (Theme.space.md + Theme.space.xxs)
            hoverEnabled: true
            focusPolicy: Qt.TabFocus
            Accessible.role: Accessible.PageTab
            Accessible.name: title
            Accessible.selected: selected
            onClicked: {
                if (!tab.selected)
                    strip.pageChosen(key)
            }
            onDoubleClicked: strip.startRename(tab.page)
            onXChanged: strip.noteTab(key, tab)
            onWidthChanged: strip.noteTab(key, tab)
            Component.onCompleted: strip.noteTab(key, tab)
            Component.onDestruction: strip.forgetTab(key)
            Keys.onPressed: event => {
                if (tab.renamingHere || !strip.canEditPage(tab.page))
                    return
                if (event.key === Qt.Key_F2) {
                    strip.startRename(tab.page)
                    event.accepted = true
                } else if (event.key === Qt.Key_Delete) {
                    strip.pageDeleted(key)
                    event.accepted = true
                }
            }

            background: Rectangle {
                color: tab.selected ? Theme.colors.stateHover : "transparent"

                StateLayer {
                    anchors.fill: parent
                    visible: !tab.selected
                    hovered: tab.hovered
                    pressed: tab.down
                }

                Rectangle {
                    visible: tab.selected
                    width: parent.width
                    height: Theme.size.tabIndicator
                    color: Theme.colors.accent
                }

                Rectangle {
                    anchors.right: parent.right
                    width: Theme.size.stroke
                    height: parent.height
                    color: Theme.colors.strokeSubtle
                }

                FocusRing {
                    visible: tab.visualFocus
                    anchors.margins: Theme.size.focusRing
                }
            }

            contentItem: Item {
                Row {
                    id: label

                    anchors.centerIn: parent
                    spacing: Theme.space.xs + Theme.space.xxs

                    Icon {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: tab.pageIcon !== ""
                        name: tab.pageIcon
                        size: Theme.size.iconSmall - Theme.space.xxs
                        color: tab.selected ? Theme.colors.accentText : Theme.colors.textTertiary
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: tab.title
                        opacity: tab.renamingHere ? 0 : 1
                        color: tab.selected || tab.hovered ? Theme.colors.textPrimary : Theme.colors.textTertiary
                        font.pixelSize: Theme.type.caption.size
                        font.weight: tab.selected ? Font.Medium : Font.Normal
                    }
                }

                MouseArea {
                    id: mouseArea

                    anchors.fill: parent
                    acceptedButtons: Qt.RightButton
                    onClicked: mouse => {
                        const at = mouseArea.mapToItem(strip, mouse.x, mouse.y)
                        strip.openPageMenu(tab.page, at)
                    }
                }
            }
        }
    }

    Menu {
        id: pageMenu

        objectName: "bpPageMenu"

        property var page: null
        property bool renameWanted: false

        onClosed: {
            const pending = pageMenu.page
            const rename = pageMenu.renameWanted
            pageMenu.page = null
            pageMenu.renameWanted = false
            if (pending !== null && rename)
                strip.startRename(pending)
        }

        MenuItem {
            objectName: "bpPageMenuRename"
            iconName: "type"
            shortcut: "F2"
            text: qsTr("Rename")
            onTriggered: {
                pageMenu.renameWanted = true
                pageMenu.close()
            }
        }

        MenuItem {
            objectName: "bpPageMenuDelete"
            iconName: "trash-2"
            shortcut: "Del"
            danger: true
            text: qsTr("Delete")
            onTriggered: {
                const key = String((pageMenu.page ?? {}).key ?? "")
                pageMenu.page = null
                strip.renaming = ""
                strip.pageDeleted(key)
            }
        }
    }

    TextField {
        id: renameField

        objectName: "bpPageRename"
        height: Theme.size.tab - Theme.space.xxs
        visible: false
        dense: true
        z: 1
        font.pixelSize: Theme.type.caption.size
        Accessible.name: qsTr("New name")
        onAccepted: strip.finishRename(strip.renamingPage, text)
        onActiveFocusChanged: {
            if (!activeFocus && visible)
                strip.finishRename(strip.renamingPage, text)
        }
        Keys.onEscapePressed: {
            const key = strip.renaming
            strip.renaming = ""
            const index = (strip.pages ?? []).findIndex(page => "page:" + String(page.key ?? "") === key)
            const tab = index >= 0 ? tabs.itemAtIndex(index) : null
            if (tab !== null)
                tab.forceActiveFocus()
            else
                strip.forceActiveFocus()
        }
    }

    Button {
        id: parentLink

        objectName: "bpParentClass"
        anchors.right: parent.right
        anchors.rightMargin: Theme.space.md
        anchors.verticalCenter: tabs.verticalCenter
        visible: strip.parentTitle !== ""
        tone: "ghost"
        small: true
        iconName: "navigation"
        text: qsTr("Parent: %1").arg(strip.parentTitle)
        toolTip: qsTr("Open the component this one is based on")
        onClicked: strip.parentChosen()
    }

    Rectangle {
        y: Theme.size.tab - height
        width: parent.width
        height: Theme.size.stroke
        color: Theme.colors.strokeSubtle
    }

    Item {
        objectName: "bpCrumbs"
        y: Theme.size.tab
        width: parent.width
        height: Theme.size.bpCrumb
        visible: strip.nested

        Row {
            x: Theme.space.md
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.xs

            Repeater {
                model: strip.nested ? strip.crumbs : []

                delegate: Row {
                    id: crumb

                    required property var modelData
                    required property int index
                    readonly property bool last: index === strip.crumbs.length - 1

                    spacing: Theme.space.xs

                    Icon {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: crumb.index > 0
                        name: "chevron-right"
                        size: Theme.size.iconSmall - Theme.space.xs
                        color: Theme.colors.textTertiary
                    }

                    Text {
                        objectName: "bpCrumb_" + crumb.index
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: crumb.modelData.title ?? ""
                        color: crumb.last || crumbArea.containsMouse ? Theme.colors.textPrimary
                                                                     : Theme.colors.textTertiary
                        font.pixelSize: Theme.type.caption.size
                        font.weight: crumb.last ? Font.DemiBold : Font.Normal

                        Accessible.role: crumb.last ? Accessible.StaticText : Accessible.Link
                        Accessible.name: text

                        MouseArea {
                            id: crumbArea

                            anchors.fill: parent
                            enabled: !crumb.last
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: strip.crumbChosen(crumb.modelData.key ?? "")
                        }
                    }
                }
            }
        }

        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: Theme.size.stroke
            color: Theme.colors.strokeSubtle
        }
    }
}
