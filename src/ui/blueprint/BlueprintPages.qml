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

                TextField {
                    id: renameField

                    objectName: "bpPageRename_" + tab.key
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    height: Theme.size.tab - Theme.space.xxs
                    visible: tab.renamingHere
                    dense: true
                    font.pixelSize: Theme.type.caption.size
                    Accessible.name: qsTr("New name")
                    onVisibleChanged: {
                        if (!visible)
                            return
                        text = tab.title
                        forceActiveFocus()
                        selectAll()
                    }
                    onAccepted: strip.finishRename(tab.page, text)
                    onActiveFocusChanged: {
                        if (!activeFocus && tab.renamingHere)
                            strip.finishRename(tab.page, text)
                    }
                    Keys.onEscapePressed: {
                        strip.renaming = ""
                        tab.forceActiveFocus()
                    }
                }
            }
        }
    }

    Menu {
        id: pageMenu

        objectName: "bpPageMenu"

        property var page: null
        property var renameAfter: null

        onClosed: {
            const pending = pageMenu.renameAfter
            pageMenu.renameAfter = null
            if (pending !== null)
                Qt.callLater(() => strip.startRename(pending))
        }

        MenuItem {
            objectName: "bpPageMenuRename"
            iconName: "type"
            shortcut: "F2"
            text: qsTr("Rename")
            onTriggered: pageMenu.renameAfter = pageMenu.page
        }

        MenuItem {
            objectName: "bpPageMenuDelete"
            iconName: "trash-2"
            shortcut: "Del"
            danger: true
            text: qsTr("Delete")
            onTriggered: {
                const key = String((pageMenu.page ?? {}).key ?? "")
                strip.renaming = ""
                strip.pageDeleted(key)
            }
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
