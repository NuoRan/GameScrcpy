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
    property var deletePage: null
    property var undoDelete: null
    property var history: null

    signal pageChosen(string key)
    signal crumbChosen(string key)
    signal parentChosen()
    signal pageRenamed(string key, string name)

    readonly property var currentPage: (pages ?? []).find(page => String(page.key ?? "") === current) ?? null

    objectName: "bpPages"
    implicitWidth: Theme.size.workbenchCenter
    implicitHeight: Theme.size.pageTabs
    activeFocusOnTab: true

    Accessible.role: Accessible.PageTabList

    Keys.onLeftPressed: if (tabs.visible) strip.step(-1)
    Keys.onRightPressed: if (tabs.visible) strip.step(1)
    Keys.onPressed: event => {
        if (!tabs.visible)
            return
        if (event.key === Qt.Key_Home) {
            strip.select(0)
            event.accepted = true
        } else if (event.key === Qt.Key_End) {
            strip.select(tabRows.count - 1)
            event.accepted = true
            return
        }
        if (strip.renaming !== "")
            return
        const page = strip.currentPage
        if (page === null || !strip.canEditPage(page))
            return
        if (event.key === Qt.Key_F2) {
            strip.startRename(page)
            event.accepted = true
        } else if (event.key === Qt.Key_Delete) {
            strip.deletePageNow(page)
            event.accepted = true
        }
    }

    function select(index: int) {
        if (index < 0 || index >= tabRows.count)
            return
        if (tabRows.get(index).key !== strip.current)
            strip.pageChosen(tabRows.get(index).key)
    }

    function step(direction: int) {
        if (tabRows.count === 0)
            return
        let index = 0
        for (let at = 0; at < tabRows.count; ++at) {
            if (tabRows.get(at).key === strip.current) {
                index = at
                break
            }
        }
        strip.select((index + direction + tabRows.count) % tabRows.count)
    }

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

    function deletePageNow(page: var) {
        if (page === null)
            return
        const key = String(page.key ?? "")
        const ask = strip.deletePage
        if (typeof ask !== "function")
            return
        const problem = String(ask(key) ?? "")
        if (problem !== "")
            return
        deleteNotice.text = qsTr("Deleted the page “%1”").arg(String(page.title ?? key))
        deleteNotice.open()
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

        objectName: "bpPageTabs"
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width - (strip.parentTitle !== "" ? parentLink.width + Theme.space.md : 0)
        height: Theme.size.chipLarge
        visible: !strip.nested
        orientation: ListView.Horizontal
        spacing: Theme.space.xs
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
                           + 2 * Theme.size.chipPaddingLarge
            hoverEnabled: true
            focusPolicy: Qt.NoFocus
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

            background: Item {
                Shadows {
                    anchors.fill: parent
                    visible: tab.selected
                    radius: height / 2
                    specs: Theme.glass.controlShadow
                }

                Rectangle {
                    anchors.fill: parent
                    radius: height / 2
                    color: tab.selected ? Theme.glass.thumb : "transparent"
                    border.width: tab.selected ? 0 : Theme.size.stroke
                    border.color: Theme.colors.strokeDefault
                }

                StateLayer {
                    anchors.fill: parent
                    radius: height / 2
                    visible: !tab.selected
                    hovered: tab.hovered
                    pressed: tab.down
                }

                FocusRing {
                    visible: tab.visualFocus
                    baseRadius: height / 2
                }
            }

            contentItem: Item {
                Row {
                    id: label

                    anchors.centerIn: parent
                    spacing: Theme.size.chipGap

                    Icon {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: tab.pageIcon !== ""
                        name: tab.pageIcon
                        size: Theme.size.iconTiny
                        color: tab.selected ? Theme.colors.textPrimary : Theme.colors.textSecondary
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: tab.title
                        opacity: tab.renamingHere ? 0 : 1
                        color: tab.selected ? Theme.colors.textPrimary : Theme.colors.textSecondary
                        font: Theme.type.smallMedium.font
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
            iconName: "pencil"
            shortcut: "F2"
            text: qsTr("Rename")
            onTriggered: {
                pageMenu.renameWanted = true
                pageMenu.close()
            }
        }

        MenuItem {
            objectName: "bpPageMenuDelete"
            iconName: "trash"
            shortcut: "Del"
            danger: true
            text: qsTr("Delete")
            onTriggered: {
                const target = pageMenu.page
                pageMenu.page = null
                strip.renaming = ""
                strip.deletePageNow(target)
            }
        }
    }

    TextField {
        id: renameField

        objectName: "bpPageRename"
        height: Theme.size.chipLarge
        visible: false
        dense: true
        z: 1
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
        anchors.verticalCenter: parent.verticalCenter
        visible: strip.parentTitle !== ""
        tone: "ghost"
        tiny: true
        iconName: "cl"
        text: qsTr("Parent: %1").arg(strip.parentTitle)
        toolTip: qsTr("Open the component this one is based on")
        onClicked: strip.parentChosen()
    }

    Row {
        objectName: "bpCrumbs"
        anchors.verticalCenter: parent.verticalCenter
        visible: strip.nested
        spacing: Theme.space.sm

        Repeater {
            model: strip.nested ? strip.crumbs : []

            delegate: Row {
                id: crumb

                required property var modelData
                required property int index
                readonly property bool last: index === strip.crumbs.length - 1

                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.sm

                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: crumb.index > 0
                    name: "cr"
                    color: Theme.colors.textDisabled
                }

                Text {
                    objectName: "bpCrumb_" + crumb.index
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: crumb.modelData.title ?? ""
                    color: crumb.last ? Theme.colors.textPrimary
                                      : crumbArea.containsMouse ? Theme.colors.textPrimary : Theme.colors.textSecondary
                    font: crumb.last ? Theme.type.label.font : Theme.type.cap.font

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

    Connections {
        target: strip.history
        enabled: deleteNotice.visible
        function onHistoryChanged() {
            deleteNotice.close()
        }
    }

    Toast {
        id: deleteNotice

        objectName: "bpPageDeletedNotice"
        actionText: qsTr("Undo")
        onActionTriggered: {
            if (typeof strip.undoDelete === "function")
                strip.undoDelete()
        }
    }

    FocusRing {
        visible: Window.activeFocusItem === strip
        baseRadius: Theme.radius.md
    }
}
}
