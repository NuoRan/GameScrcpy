pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Column {
    id: tours

    property var chapters: []
    property var seenChapters: ({})
    property var seenPages: ({})
    readonly property bool wholeSeen: AppSettings.tourSeen("welcome")
    readonly property var pages: [
        { key: "devices", name: qsTr("Devices"), icon: "phone" },
        { key: "mirror", name: qsTr("The mirror window"), icon: "monplay" },
        { key: "keymap", name: qsTr("The key mapping editor"), icon: "pencil" },
        { key: "logic", name: qsTr("The logic view"), icon: "workflow" },
        { key: "profiles", name: qsTr("Profiles"), icon: "layers" },
        { key: "tasks", name: qsTr("Tasks"), icon: "bot" },
        { key: "extensions", name: qsTr("Extensions"), icon: "puzzle" },
        { key: "settings", name: qsTr("Settings"), icon: "gear" },
        { key: "assistant", name: qsTr("The AI assistant"), icon: "sparkles" }
    ]

    signal tourWanted(string key)
    signal homeWanted()

    function readSeen() {
        const marks = {}
        for (const entry of tours.chapters)
            marks[entry.chapter] = AppSettings.tourChapterSeen("welcome", entry.chapter)
        tours.seenChapters = marks
        const pageMarks = {}
        for (const page of tours.pages)
            pageMarks[page.key] = AppSettings.tourSeen(page.key)
        tours.seenPages = pageMarks
    }

    onChaptersChanged: tours.readSeen()
    Component.onCompleted: tours.readSeen()

    Connections {
        target: AppSettings

        function onToursChanged() {
            tours.readSeen()
        }
    }

    Row {
        objectName: "helpToursCrumbs"
        spacing: Theme.space.xs

        T.AbstractButton {
            id: helpCrumb

            objectName: "helpToursHome"
            hoverEnabled: true
            focusPolicy: Qt.TabFocus
            text: qsTr("Help")
            Accessible.name: helpCrumb.text
            onClicked: tours.homeWanted()

            contentItem: Text {
                textFormat: Text.PlainText
                text: helpCrumb.text + " ›"
                color: helpCrumb.hovered ? Theme.colors.textPrimary : Theme.colors.textTertiary
                font: Theme.type.cap.font
            }

            background: FocusRing {
                visible: helpCrumb.visualFocus
                baseRadius: Theme.radius.xs
            }
        }

        Text {
            textFormat: Text.PlainText
            text: qsTr("Tours")
            color: Theme.colors.textTertiary
            font: Theme.type.cap.font
        }
    }

    Text {
        objectName: "helpTitle"
        width: parent.width
        topPadding: Theme.space.sm - Theme.space.xxs
        textFormat: Text.PlainText
        text: qsTr("Tours")
        color: Theme.colors.textPrimary
        font: Theme.type.display.font
        Accessible.role: Accessible.Heading
    }

    Item {
        width: parent.width
        height: Theme.space.md + Theme.space.xxs + Theme.size.buttonSmall

        Button {
            objectName: "helpTourWhole"
            anchors.bottom: parent.bottom
            small: true
            tone: "primary"
            iconName: "play"
            text: qsTr("Start the whole tour from the beginning")
            onClicked: tours.tourWanted("welcome:0")
        }
    }

    Text {
        topPadding: Theme.space.lg + Theme.space.xxs
        bottomPadding: Theme.space.sm
        textFormat: Text.PlainText
        text: qsTr("The whole tour")
        color: Theme.colors.textTertiary
        font: Theme.type.micro.font
    }

    GridLayout {
        width: parent.width
        columns: Math.max(1, tours.chapters.length)
        columnSpacing: Theme.space.sm + Theme.space.xxs
        uniformCellWidths: true

        Repeater {
            model: tours.chapters

            delegate: Item {
                id: chapter

                required property var modelData
                required property int index

                objectName: "helpTourChapter"
                Layout.fillWidth: true
                implicitHeight: chapterColumn.implicitHeight + 2 * Theme.space.md

                GlassPanel {
                    anchors.fill: parent
                    level: GlassPanel.Card
                    radius: Theme.radius.lg
                }

                Column {
                    id: chapterColumn

                    x: Theme.space.md
                    y: Theme.space.md
                    width: parent.width - 2 * x

                    Text {
                        width: parent.width
                        textFormat: Text.PlainText
                        text: qsTr("%1 · %2").arg(chapter.index + 1).arg(chapter.modelData.name)
                        elide: Text.ElideRight
                        color: Theme.colors.textPrimary
                        font: Theme.type.label.font
                    }

                    Text {
                        objectName: "helpTourChapterSeen"
                        topPadding: Theme.space.xs
                        textFormat: Text.PlainText
                        text: tours.seenChapters[chapter.modelData.chapter] === true ? qsTr("Seen") : qsTr("Not seen")
                        color: Theme.colors.textTertiary
                        font: Theme.type.cap.font
                    }

                    Item {
                        width: parent.width
                        height: Theme.space.sm + Theme.size.buttonTiny

                        Button {
                            anchors.bottom: parent.bottom
                            tiny: true
                            tone: "ghost"
                            iconName: "play"
                            text: qsTr("Watch")
                            onClicked: tours.tourWanted(chapter.modelData.key)
                        }
                    }
                }
            }
        }
    }

    Text {
        topPadding: Theme.space.lg + Theme.space.xxs
        bottomPadding: Theme.space.sm
        textFormat: Text.PlainText
        text: qsTr("Page tours")
        color: Theme.colors.textTertiary
        font: Theme.type.micro.font
    }

    Item {
        width: parent.width
        height: pageList.implicitHeight + 2 * Theme.space.xs

        GlassPanel {
            anchors.fill: parent
            level: GlassPanel.Card
            radius: Theme.radius.lg
        }

        Column {
            id: pageList

            x: Theme.space.sm
            y: Theme.space.xs
            width: parent.width - 2 * x

            Repeater {
                model: tours.pages

                delegate: ListRow {
                    id: pageRow

                    required property var modelData

                    objectName: "helpTourPage"
                    width: pageList.width
                    height: Theme.size.settingCompact
                    iconName: pageRow.modelData.icon
                    text: pageRow.modelData.name
                    detail: tours.seenPages[pageRow.modelData.key] === true ? qsTr("Seen") : ""
                    onClicked: tours.tourWanted(pageRow.modelData.key)

                    Button {
                        tiny: true
                        tone: "ghost"
                        iconName: "play"
                        text: qsTr("Watch")
                        onClicked: tours.tourWanted(pageRow.modelData.key)
                    }
                }
            }
        }
    }
}
