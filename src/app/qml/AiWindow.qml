pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Window {
    id: root

    readonly property var context: AiChats.lastContext
    readonly property string windowText: {
        switch (root.context.window ?? "") {
        case "mirror":
            return qsTr("Mirror window")
        case "editor":
            return qsTr("Key mapping editor")
        case "logic":
            return qsTr("Logic editor")
        case "vision":
            return qsTr("Vision workbench")
        case "script":
            return qsTr("Logic window")
        default:
            return qsTr("Main window")
        }
    }
    readonly property string pageText: {
        switch (root.context.page ?? "") {
        case "devices":
            return qsTr("Devices")
        case "profiles":
            return qsTr("Profiles")
        case "tasks":
            return qsTr("Tasks")
        case "extensions":
            return qsTr("Extensions")
        case "settings":
            return qsTr("Settings")
        case "help":
            return qsTr("Help")
        default:
            return ""
        }
    }
    readonly property string whereText: {
        const parts = [root.windowText, root.context.phone ?? "", root.context.profileName ?? ""]
            .filter(part => part !== "")
        if (parts.length === 1 && root.pageText !== "")
            parts.push(root.pageText)
        return qsTr("Now: %1").arg(parts.join(" · "))
    }
    readonly property string searched: chatSearch.text.trim()
    readonly property var groups: {
        if (root.searched !== "")
            return [{ heading: "", entries: AiChats.search(root.searched) }]
        const weekAgo = Date.now() - 7 * 24 * 3600 * 1000
        const today = []
        const week = []
        const older = []
        for (const entry of AiChats.recent) {
            if (entry.today === true)
                today.push(entry)
            else if (new Date(entry.updated).getTime() >= weekAgo)
                week.push(entry)
            else
                older.push(entry)
        }
        return [{ heading: qsTr("Today"), entries: today, today: true },
                { heading: qsTr("This week"), entries: week },
                { heading: qsTr("Earlier"), entries: older }].filter(group => group.entries.length > 0)
    }

    objectName: "aiWindow"
    width: Theme.size.aiWindowWidth
    height: Theme.size.aiWindowHeight
    minimumWidth: Theme.size.aiWindowMinWidth
    minimumHeight: Theme.size.aiWindowMinHeight
    visible: false
    title: qsTr("AI assistant — GameScrcpy")
    color: Theme.glass.base

    onClosing: AiChats.windowOpen = false
    onVisibleChanged: {
        if (!root.visible)
            Qt.callLater(root.destroy)
    }

    AmbientBackdrop {
        objectName: "aiAmbience"
        z: -1
        anchors.fill: parent
        frostSource: true
    }

    WindowChrome {
        id: chrome

        window: root
        titleBar: titleBarItem
        minimizeButton: titleBarItem.minimizeButton
        maximizeButton: titleBarItem.maximizeButton
        closeButton: titleBarItem.closeButton
        darkMode: Theme.dark
    }

    TitleBar {
        id: titleBarItem

        window: root
        searchShown: false
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
    }

    Item {
        id: islands

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: titleBarItem.bottom
        anchors.bottom: parent.bottom
        anchors.leftMargin: Theme.size.islandGap
        anchors.rightMargin: Theme.size.islandGap
        anchors.bottomMargin: Theme.size.islandGap

        GlassPanel {
            id: listIsland

            objectName: "aiWindowSidebar"
            width: Theme.size.aiWindowList
            height: parent.height
            level: GlassPanel.Island

            Button {
                id: newButton

                objectName: "aiWindowNew"
                x: Theme.space.md
                y: Theme.space.md
                width: parent.width - 2 * Theme.space.md
                small: true
                iconName: "plus"
                text: qsTr("New conversation")
                onClicked: AiChats.newConversation()
            }

            SearchField {
                id: chatSearch

                objectName: "aiWindowSearch"
                anchors.left: newButton.left
                anchors.right: newButton.right
                anchors.top: newButton.bottom
                anchors.topMargin: Theme.space.sm + Theme.space.xxs
                dense: true
                placeholderText: qsTr("Search conversations")
            }

            Text {
                objectName: "aiWindowEmpty"
                anchors.left: newButton.left
                anchors.right: newButton.right
                anchors.top: chatSearch.bottom
                anchors.topMargin: Theme.space.lg
                visible: root.groups.length === 0
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: root.searched !== "" ? qsTr("No conversation matches") : qsTr("No saved conversations yet")
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }

            ListView {
                id: recentList

                objectName: "aiWindowRecent"
                anchors.left: newButton.left
                anchors.right: newButton.right
                anchors.top: chatSearch.bottom
                anchors.bottom: chatCount.top
                anchors.bottomMargin: Theme.space.sm
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: root.groups

                T.ScrollBar.vertical: ScrollBar {}

                delegate: Column {
                    id: group

                    required property var modelData
                    required property int index

                    width: ListView.view ? ListView.view.width : 0

                    Text {
                        objectName: "aiWindowGroupTitle"
                        visible: group.modelData.heading !== ""
                        leftPadding: Theme.space.xs
                        topPadding: group.index === 0 ? Theme.space.md + Theme.space.xxs : Theme.space.md
                        bottomPadding: Theme.space.sm - Theme.space.xxs
                        textFormat: Text.PlainText
                        text: group.modelData.heading
                        color: Theme.colors.textTertiary
                        font: Theme.type.micro.font
                    }

                    Item {
                        visible: group.modelData.heading === ""
                        width: 1
                        height: Theme.space.sm
                    }

                    Repeater {
                        model: group.modelData.entries

                        delegate: Rectangle {
                            id: recentRow

                            required property var modelData
                            readonly property bool chosen: recentRow.modelData.id === AiChats.current

                            objectName: "aiWindowRecentRow"
                            width: group.width
                            height: Theme.size.aiConversationRow
                            radius: Theme.radius.md
                            color: recentRow.chosen ? Theme.colors.stateSelected
                                                    : rowHover.hovered ? Theme.colors.stateHover : "transparent"

                            activeFocusOnTab: true
                            Accessible.role: Accessible.ListItem
                            Accessible.name: recentTitle.text
                            Accessible.selected: recentRow.chosen
                            Accessible.onPressAction: AiChats.open(recentRow.modelData.id)
                            Keys.onSpacePressed: AiChats.open(recentRow.modelData.id)
                            Keys.onReturnPressed: AiChats.open(recentRow.modelData.id)
                            Keys.onEnterPressed: AiChats.open(recentRow.modelData.id)

                            FocusRing {
                                visible: recentRow.activeFocus
                                baseRadius: Theme.radius.md
                            }

                            Column {
                                anchors.left: parent.left
                                anchors.leftMargin: Theme.space.sm + Theme.space.xxs
                                anchors.right: removeButton.visible ? removeButton.left : parent.right
                                anchors.rightMargin: Theme.space.sm + Theme.space.xxs
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: Theme.space.xxs / 2

                                Text {
                                    id: recentTitle

                                    width: parent.width
                                    textFormat: Text.PlainText
                                    text: recentRow.modelData.title !== "" ? recentRow.modelData.title
                                                                           : qsTr("Untitled conversation")
                                    elide: Text.ElideRight
                                    color: Theme.colors.textPrimary
                                    font: Theme.type.label.font
                                }

                                Text {
                                    width: parent.width
                                    textFormat: Text.PlainText
                                    text: Qt.formatDateTime(recentRow.modelData.updated,
                                                            recentRow.modelData.today === true ? "hh:mm" : "MM-dd")
                                    elide: Text.ElideRight
                                    color: Theme.colors.textTertiary
                                    font: Theme.type.cap.figures
                                }
                            }

                            HoverHandler {
                                id: rowHover

                                cursorShape: Qt.PointingHandCursor
                            }

                            TapHandler {
                                onTapped: AiChats.open(recentRow.modelData.id)
                            }

                            ToolbarButton {
                                id: removeButton

                                objectName: "aiWindowRemove"
                                anchors.right: parent.right
                                anchors.rightMargin: Theme.space.xs
                                anchors.verticalCenter: parent.verticalCenter
                                visible: rowHover.hovered || recentRow.activeFocus || removeButton.activeFocus
                                compact: true
                                iconName: "trash"
                                text: qsTr("Delete this conversation")
                                onClicked: {
                                    const problem = AiChats.remove(recentRow.modelData.id)
                                    if (problem !== "")
                                        notice.show(problem, "bad")
                                }
                            }
                        }
                    }
                }
            }

            Text {
                id: chatCount

                objectName: "aiWindowCount"
                x: Theme.space.lg
                anchors.bottom: parent.bottom
                anchors.bottomMargin: Theme.space.md + Theme.space.xxs
                textFormat: Text.PlainText
                text: qsTr("%n conversation(s)", "", AiChats.recent.length)
                color: Theme.colors.textTertiary
                font: Theme.type.cap.figures
            }
        }

        GlassPanel {
            id: chatIsland

            objectName: "aiWindowMain"
            anchors.left: listIsland.right
            anchors.leftMargin: Theme.size.islandGap
            anchors.right: sightIsland.left
            anchors.rightMargin: Theme.size.islandGap
            height: parent.height
            level: GlassPanel.Island

            Item {
                id: header

                width: parent.width
                height: Theme.size.aiHeader

                Icon {
                    id: headerIcon

                    x: Theme.space.lg + Theme.space.xxs
                    anchors.verticalCenter: parent.verticalCenter
                    name: "sparkles"
                    color: Theme.colors.accentText
                }

                Text {
                    objectName: "aiWindowWhere"
                    anchors.left: headerIcon.right
                    anchors.leftMargin: Theme.space.sm
                    anchors.right: headerActions.left
                    anchors.rightMargin: Theme.space.sm
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: root.whereText
                    elide: Text.ElideRight
                    color: Theme.colors.textPrimary
                    font: Theme.type.label.font
                }

                Row {
                    id: headerActions

                    anchors.right: parent.right
                    anchors.rightMargin: Theme.space.sm - Theme.space.xxs
                    anchors.verticalCenter: parent.verticalCenter

                    ToolbarButton {
                        objectName: "aiWindowPin"
                        iconName: "pin"
                        text: qsTr("Keep on top")
                        selected: AiAssistant.windowOnTop
                        onClicked: AiAssistant.setWindowOnTop(!AiAssistant.windowOnTop)
                    }

                    ToolbarButton {
                        objectName: "aiWindowBack"
                        iconName: "back"
                        text: qsTr("Back to the main window")
                        onClicked: root.close()
                    }
                }

                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: Theme.size.stroke
                    color: Theme.glass.divider
                }
            }

            AiPanel {
                id: windowPanel

                objectName: "aiWindowPanel"
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: header.bottom
                anchors.bottom: parent.bottom
                roomy: true
                context: root.context
                shown: root.active
                editorUnsaved: root.context.editorUnsaved === true
            }
        }

        GlassPanel {
            id: sightIsland

            objectName: "aiWindowSightRail"
            anchors.right: parent.right
            width: Theme.size.aiWindowSide
            height: parent.height
            level: GlassPanel.Island

            Flickable {
                id: sightScroll

                objectName: "aiWindowSightScroll"
                anchors.fill: parent
                anchors.margins: Theme.space.md + Theme.space.xxs
                contentWidth: width
                contentHeight: sightColumn.implicitHeight
                boundsBehavior: Flickable.StopAtBounds
                clip: true

                T.ScrollBar.vertical: ScrollBar {}

                AiSightPanel {
                    id: sightColumn

                    objectName: "aiWindowSight"
                    width: sightScroll.width
                    context: root.context
                    onSuggestionChosen: words => windowPanel.suggest(words)
                }
            }
        }
    }

    Component.onCompleted: {
        flags = AiAssistant.windowOnTop ? Qt.Window | Qt.WindowStaysOnTopHint : Qt.Window
        chrome.attach()
        if (AppSettings.placeWindow(root, "assistant"))
            root.showMaximized()
        else
            root.show()
    }

    Connections {
        target: AiAssistant

        function onSetupChanged() {
            root.flags = AiAssistant.windowOnTop ? Qt.Window | Qt.WindowStaysOnTopHint : Qt.Window
        }
    }

    Toast {
        id: notice

        objectName: "aiWindowNotice"
    }
}
