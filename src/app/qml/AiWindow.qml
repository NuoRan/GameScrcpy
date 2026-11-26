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
        const subject = root.context.phone || root.context.profileName || root.pageText
        return subject !== "" ? qsTr("Looking at: %1 · %2").arg(root.windowText).arg(subject)
                              : qsTr("Looking at: %1").arg(root.windowText)
    }

    objectName: "aiWindow"
    width: 1180
    height: 760
    minimumWidth: 860
    minimumHeight: 520
    visible: false
    title: qsTr("AI assistant — GameScrcpy")
    color: Theme.glass.base

    onClosing: AiChats.windowOpen = false
    onVisibleChanged: {
        if (!root.visible)
            Qt.callLater(root.destroy)
    }

    AmbientBackdrop {
        id: ambience

        readonly property Backdrop origin: Backdrops.forWindow(root)

        objectName: "aiAmbience"
        z: -1
        anchors.fill: parent
        kind: origin !== null ? origin.kind : "studio"
        source: origin !== null ? origin.url : ""
        screenRect: origin !== null ? origin.monitor : Qt.rect(0, 0, 0, 0)
        brightest: origin !== null ? origin.brightness : -1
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
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
    }

    Item {
        id: sidebar

        objectName: "aiWindowSidebar"
        anchors.left: parent.left
        anchors.top: titleBarItem.bottom
        anchors.bottom: parent.bottom
        width: Theme.size.aiWindowSidebar

        Button {
            id: newButton

            objectName: "aiWindowNew"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: Theme.space.md
            iconName: "plus"
            text: qsTr("New conversation")
            onClicked: AiChats.newConversation()
        }

        SearchField {
            id: chatSearch

            objectName: "aiWindowSearch"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: newButton.bottom
            anchors.leftMargin: Theme.space.md
            anchors.rightMargin: Theme.space.md
            anchors.topMargin: Theme.space.sm
            placeholderText: qsTr("Search conversations")
            Keys.onEscapePressed: clear()
        }

        Text {
            id: recentHeading

            anchors.left: parent.left
            anchors.leftMargin: Theme.space.lg
            anchors.top: chatSearch.bottom
            anchors.topMargin: Theme.space.lg
            textFormat: Text.PlainText
            text: chatSearch.text.trim() !== "" ? qsTr("Results") : qsTr("%n conversation(s)", "", AiChats.recent.length)
            color: Theme.colors.textTertiary
            font.pixelSize: Theme.type.micro.size
            font.weight: Theme.type.micro.weight
        }

        Text {
            objectName: "aiWindowEmpty"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: recentHeading.bottom
            anchors.margins: Theme.space.lg
            visible: AiChats.recent.length === 0
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: qsTr("No saved conversations yet")
            color: Theme.colors.textTertiary
            font.pixelSize: Theme.type.caption.size
        }

        ListView {
            id: recentList

            objectName: "aiWindowRecent"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: recentHeading.bottom
            anchors.bottom: parent.bottom
            anchors.leftMargin: Theme.space.sm
            anchors.rightMargin: Theme.space.sm
            anchors.topMargin: Theme.space.xs
            anchors.bottomMargin: Theme.space.md
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            spacing: Theme.space.xxs

            T.ScrollBar.vertical: ScrollBar {}

            readonly property var today: AiChats.recent.filter(entry => entry.today === true)
            readonly property var older: AiChats.recent.filter(entry => entry.today !== true)

            model: chatSearch.text.trim() !== ""
                   ? [{ heading: "", entries: AiChats.search(chatSearch.text.trim()) }]
                   : [{ heading: qsTr("Today"), entries: recentList.today },
                      { heading: qsTr("Earlier"), entries: recentList.older }]

            delegate: Column {
                id: group

                required property var modelData

                width: ListView.view ? ListView.view.width : 0

                Text {
                    objectName: "aiWindowGroupTitle"
                    width: parent.width
                    x: Theme.space.sm
                    height: group.modelData.entries.length > 0 ? implicitHeight + Theme.space.xs : 0
                    visible: group.modelData.entries.length > 0
                    textFormat: Text.PlainText
                    text: group.modelData.heading
                    color: Theme.colors.textTertiary
                    font.pixelSize: Theme.type.micro.size
                    font.weight: Theme.type.micro.weight
                }

                Repeater {
                    model: group.modelData.entries

                    delegate: Rectangle {
                        id: recentRow

                        required property var modelData
                        readonly property bool chosen: recentRow.modelData.id === AiChats.current

                        objectName: "aiWindowRecentRow"
                        width: group.width
                        height: Theme.size.listItem + Theme.space.sm
                        radius: Theme.radius.md
                        color: recentRow.chosen ? Theme.colors.stateSelected
                                                : rowHover.hovered ? Theme.colors.stateHover : "transparent"

                        Accessible.role: Accessible.ListItem
                        Accessible.name: recentTitle.text
                        Accessible.onPressAction: AiChats.open(recentRow.modelData.id)

                        Text {
                            id: recentTitle

                            anchors.left: parent.left
                            anchors.leftMargin: Theme.space.sm
                            anchors.right: removeButton.left
                            anchors.rightMargin: Theme.space.xs
                            y: Theme.space.xs
                            textFormat: Text.PlainText
                            text: recentRow.modelData.title !== "" ? recentRow.modelData.title
                                                                   : qsTr("Untitled conversation")
                            elide: Text.ElideRight
                            color: Theme.colors.textPrimary
                            font.pixelSize: Theme.type.label.size
                        }

                        Text {
                            anchors.left: recentTitle.left
                            anchors.right: recentTitle.right
                            anchors.top: recentTitle.bottom
                            textFormat: Text.PlainText
                            text: (recentRow.modelData.line ?? "") !== "" ? recentRow.modelData.line
                                  : Qt.formatDateTime(recentRow.modelData.updated, "yyyy-MM-dd hh:mm")
                            elide: Text.ElideRight
                            color: Theme.colors.textTertiary
                            font.pixelSize: Theme.type.caption.size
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
                            anchors.rightMargin: Theme.space.xxs
                            anchors.verticalCenter: parent.verticalCenter
                            visible: rowHover.hovered || recentRow.chosen
                            iconName: "trash-2"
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
    }

    GlassPanel {
        id: mainIsland

        anchors.left: sidebar.right
        anchors.right: parent.right
        anchors.top: titleBarItem.bottom
        anchors.bottom: parent.bottom
        anchors.rightMargin: Theme.glass.islandGap
        anchors.bottomMargin: Theme.glass.islandGap
        level: GlassPanel.Island
        radius: Theme.radius.xl
    }

    Item {
        id: main

        anchors.fill: mainIsland

        Item {
            id: header

            width: parent.width
            height: Theme.size.toolbar

            Icon {
                id: headerIcon

                anchors.left: parent.left
                anchors.leftMargin: Theme.space.lg
                anchors.verticalCenter: parent.verticalCenter
                name: "sparkles"
                size: Theme.size.iconSmall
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
                color: Theme.colors.textSecondary
                font.pixelSize: Theme.type.label.size
            }

            Row {
                id: headerActions

                anchors.right: parent.right
                anchors.rightMargin: Theme.space.sm
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.xxs

                ToolbarButton {
                    objectName: "aiWindowPin"
                    iconName: "pin"
                    text: qsTr("Keep on top")
                    selected: AiAssistant.windowOnTop
                    onClicked: AiAssistant.setWindowOnTop(!AiAssistant.windowOnTop)
                }

                ToolbarButton {
                    objectName: "aiWindowBack"
                    iconName: "arrow-left"
                    text: qsTr("Back to the main window")
                    onClicked: root.close()
                }
            }

            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: Theme.size.stroke
                color: Theme.colors.strokeSubtle
            }
        }

        AiPanel {
            objectName: "aiWindowPanel"
            anchors.left: parent.left
            anchors.right: sightRail.left
            anchors.top: header.bottom
            anchors.bottom: parent.bottom
            color: "transparent"
            context: root.context
            shown: root.active
            editorUnsaved: root.context.editorUnsaved === true
        }

        Rectangle {
            id: sightRail

            objectName: "aiWindowSightRail"
            anchors.right: parent.right
            anchors.top: header.bottom
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Theme.radius.xl
            width: Theme.size.aiSightRail
            color: "transparent"

            Rectangle {
                anchors.left: parent.left
                width: Theme.size.stroke
                height: parent.height
                color: Theme.colors.strokeSubtle
            }

            Flickable {
                id: sightScroll

                objectName: "aiWindowSightScroll"
                anchors.fill: parent
                anchors.margins: Theme.space.lg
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
