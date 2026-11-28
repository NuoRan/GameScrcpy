pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Column {
    id: home

    property var homeData: ({})
    readonly property var guides: home.homeData.guides ?? []
    readonly property var popular: home.homeData.popular ?? []
    readonly property bool searching: HelpLibrary.query.trim() !== ""
    readonly property var groups: {
        const list = []
        for (const entry of HelpLibrary.contents) {
            if (entry.kind === "group")
                continue
            if (entry.kind === "section") {
                if (list.length > 0)
                    list[list.length - 1].sections.push(entry)
                continue
            }
            list.push({ entry: entry, sections: [] })
        }
        return list
    }
    readonly property int hitCount: home.groups.reduce((sum, group) => sum + Math.max(1, group.sections.length), 0)
    readonly property int across: home.width >= Theme.size.helpGridThree ? 3 : 2
    readonly property var drawn: ({ connecting: "connect", "mirror-window": "mirror", "keymap-editor": "editor",
                                    profiles: "profiles", scripts: "logic", blueprints: "logic", faq: "faq" })
    property var tours: []

    signal linkActivated(string link)
    signal tourWanted(string key)

    function capsOf(state: CommandState): list<string> {
        return state.shortcut !== "" ? Commands.shortcutCaps(state.command) : []
    }

    function focusSearch() {
        bigSearch.forceActiveFocus(Qt.ShortcutFocusReason)
    }

    function marked(text: string): string {
        const query = HelpLibrary.query.trim().toLowerCase()
        const entities = { "&": "&amp;", "<": "&lt;", ">": "&gt;", "\"": "&quot;" }
        const plain = Array.from(text).map(letter => entities[letter] ?? letter).join("")
        if (query === "")
            return plain
        const at = text.toLowerCase().indexOf(query)
        if (at < 0)
            return plain
        const escape = part => Array.from(part).map(letter => entities[letter] ?? letter).join("")
        return escape(text.slice(0, at)) + "<font color=\"" + Theme.colors.accentText.toString() + "\">"
               + escape(text.slice(at, at + query.length)) + "</font>" + escape(text.slice(at + query.length))
    }

    spacing: 0

    CommandState {
        id: helpCommand

        command: "app.help"
    }

    CommandState {
        id: paletteCommand

        command: "app.commandPalette"
    }

    CommandState {
        id: assistantCommand

        command: "app.assistant"
    }

    CommandState {
        id: fullScreenCommand

        command: "device.fullscreen"
    }

    component SmallCard: Item {
        id: smallCard

        property string title
        default property alias rows: cardRows.data

        implicitHeight: cardColumn.implicitHeight + 2 * Theme.space.md

        GlassPanel {
            anchors.fill: parent
            level: GlassPanel.Card
            radius: Theme.radius.lg
        }

        Column {
            id: cardColumn

            x: Theme.space.md + Theme.space.xxs
            y: Theme.space.md
            width: parent.width - 2 * x

            Text {
                textFormat: Text.PlainText
                text: smallCard.title
                color: Theme.colors.textPrimary
                font: Theme.type.label.font
            }

            Column {
                id: cardRows

                width: parent.width
            }
        }
    }

    component LineButton: T.AbstractButton {
        id: lineButton

        property string iconName
        property color iconColor: Theme.colors.textTertiary

        width: parent ? parent.width : implicitWidth
        implicitHeight: Theme.size.helpCardRow
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus

        Accessible.role: Accessible.Link
        Accessible.name: lineButton.text

        contentItem: Row {
            spacing: Theme.space.sm

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                name: lineButton.iconName
                color: lineButton.iconColor
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                width: lineButton.width - Theme.size.icon - parent.spacing
                textFormat: Text.PlainText
                text: lineButton.text
                elide: Text.ElideRight
                color: lineButton.hovered ? Theme.colors.accentText : Theme.colors.textPrimary
                font: Theme.type.small.font
            }
        }

        background: FocusRing {
            visible: lineButton.visualFocus
            baseRadius: Theme.radius.sm
        }
    }

    Item {
        id: hero

        width: parent.width
        height: Math.max(heroText.implicitHeight, heroArt.present ? heroArt.height : 0) + 2 * Theme.space.xl + Theme.space.xxs

        GlassPanel {
            anchors.fill: parent
            level: GlassPanel.Card
            radius: Theme.radius.lg
        }

        Column {
            id: heroText

            x: Theme.space.xxl
            y: Theme.space.xl + Theme.space.xxs
            width: parent.width - 2 * Theme.space.xxl - (heroArt.present ? heroArt.width + Theme.space.xxl : 0)

            Text {
                visible: !home.searching
                textFormat: Text.PlainText
                text: qsTr("Help")
                color: Theme.colors.accentText
                font: Theme.type.micro.font
            }

            Text {
                objectName: "helpHomeTitle"
                visible: !home.searching
                width: parent.width
                topPadding: Theme.space.sm - Theme.space.xxs
                textFormat: Text.PlainText
                text: qsTr("What can we help you with?")
                wrapMode: Text.Wrap
                color: Theme.colors.textPrimary
                font: Theme.type.display.font
                Accessible.role: Accessible.Heading
            }

            Item {
                width: parent.width
                height: (home.searching ? 0 : Theme.space.md + Theme.space.xxs) + Theme.size.helpSearch

                SearchField {
                    id: bigSearch

                    objectName: "helpHomeSearch"
                    anchors.bottom: parent.bottom
                    width: parent.width
                    implicitHeight: Theme.size.helpSearch
                    font: Theme.type.body.font
                    placeholderText: qsTr("Search help")
                    shortcut: helpCommand.shortcut
                    text: HelpLibrary.query
                    onTextEdited: HelpLibrary.query = text
                    onAccepted: {
                        const first = home.groups[0]
                        if (first !== undefined)
                            home.linkActivated("help:" + (first.sections.length > 0
                                                          ? first.sections[0].of + "#" + first.sections[0].anchor
                                                          : first.entry.slug))
                    }
                }
            }

            Flow {
                visible: !home.searching
                width: parent.width
                topPadding: Theme.space.sm + Theme.space.xxs
                spacing: Theme.space.sm - Theme.space.xxs

                Repeater {
                    model: [qsTr("USB debugging"), qsTr("Wireless pairing"), qsTr("Keys do nothing"), qsTr("Recording"),
                            qsTr("First blueprint")]

                    delegate: Chip {
                        id: suggestion

                        required property string modelData

                        objectName: "helpSuggestion"
                        text: modelData
                        Accessible.role: Accessible.Button

                        HoverHandler {
                            cursorShape: Qt.PointingHandCursor
                        }

                        TapHandler {
                            onTapped: HelpLibrary.query = suggestion.modelData
                        }
                    }
                }
            }
        }

        HelpIllustration {
            id: heroArt

            readonly property bool present: !home.searching && home.width >= Theme.size.helpHeroMin
            anchors.right: parent.right
            anchors.rightMargin: Theme.space.xxl
            anchors.verticalCenter: parent.verticalCenter
            visible: present
            width: Theme.size.helpHeroArtWidth
            height: Theme.size.helpHeroArtHeight
            kind: "connect"
        }
    }

    Column {
        objectName: "helpResults"
        width: parent.width
        visible: home.searching
        spacing: Theme.space.sm + Theme.space.xxs

        Text {
            bottomPadding: Theme.space.xs
            textFormat: Text.PlainText
            text: home.groups.length > 0 ? qsTr("“%1” · %n result(s)", "", home.hitCount).arg(HelpLibrary.query.trim())
                                         : qsTr("No article matches “%1”.").arg(HelpLibrary.query.trim())
            color: Theme.colors.textPrimary
            font: Theme.type.title.font
        }

        Repeater {
            model: home.groups

            delegate: Item {
                id: result

                required property var modelData

                objectName: "helpResult"
                width: parent ? parent.width : 0
                height: resultColumn.implicitHeight + 2 * Theme.space.md

                GlassPanel {
                    anchors.fill: parent
                    level: GlassPanel.Card
                    radius: Theme.radius.lg
                }

                Column {
                    id: resultColumn

                    x: Theme.space.md + Theme.space.xxs
                    y: Theme.space.md
                    width: parent.width - 2 * x

                    T.AbstractButton {
                        id: articleLink

                        width: parent.width
                        implicitHeight: Theme.size.tileSmall
                        hoverEnabled: true
                        onClicked: home.linkActivated("help:" + (result.modelData.entry.slug ?? ""))

                        Accessible.role: Accessible.Link
                        Accessible.name: result.modelData.entry.title ?? ""

                        contentItem: Row {
                            spacing: Theme.space.sm

                            Tile {
                                anchors.verticalCenter: parent.verticalCenter
                                small: true
                                tone: "slate"
                                iconName: result.modelData.entry.icon ?? "doc"
                            }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                textFormat: Text.StyledText
                                text: home.marked(result.modelData.entry.title ?? "")
                                color: articleLink.hovered ? Theme.colors.accentText : Theme.colors.textPrimary
                                font: Theme.type.label.font
                            }
                        }

                        background: FocusRing {
                            visible: articleLink.visualFocus
                            baseRadius: Theme.radius.sm
                        }
                    }

                    Repeater {
                        model: result.modelData.sections

                        delegate: T.AbstractButton {
                            id: sectionLink

                            required property var modelData

                            objectName: "helpResultSection"
                            x: Theme.size.tileSmall + Theme.space.sm
                            width: resultColumn.width - x
                            implicitHeight: Theme.size.helpCardRow
                            hoverEnabled: true
                            onClicked: home.linkActivated("help:" + sectionLink.modelData.of + "#" + sectionLink.modelData.anchor)

                            Accessible.role: Accessible.Link
                            Accessible.name: sectionLink.modelData.title ?? ""

                            contentItem: Row {
                                spacing: Theme.space.sm

                                Icon {
                                    anchors.verticalCenter: parent.verticalCenter
                                    name: "cr"
                                    color: Theme.colors.textTertiary
                                }

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    textFormat: Text.StyledText
                                    text: home.marked(sectionLink.modelData.title ?? "")
                                    color: sectionLink.hovered ? Theme.colors.accentText : Theme.colors.textPrimary
                                    font: Theme.type.text13.font
                                }
                            }

                            background: FocusRing {
                                visible: sectionLink.visualFocus
                                baseRadius: Theme.radius.sm
                            }
                        }
                    }
                }
            }
        }
    }

    Item {
        visible: !home.searching
        width: parent.width
        height: Theme.space.md
    }

    RowLayout {
        visible: !home.searching
        width: parent.width
        spacing: Theme.space.md

        SmallCard {
            objectName: "helpQuestions"
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.horizontalStretchFactor: 5
            Layout.alignment: Qt.AlignTop
            title: qsTr("Common questions")

            Repeater {
                model: home.popular.slice(0, 3)

                delegate: LineButton {
                    required property var modelData

                    objectName: "helpPopular"
                    iconName: "help"
                    text: modelData.title ?? ""
                    onClicked: home.linkActivated("help:" + modelData.slug + "#" + modelData.anchor)
                }
            }
        }

        SmallCard {
            objectName: "helpShortcuts"
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.horizontalStretchFactor: 4
            Layout.alignment: Qt.AlignTop
            title: qsTr("Keyboard shortcuts")

            Repeater {
                model: [paletteCommand, assistantCommand, fullScreenCommand]

                delegate: Item {
                    id: shortcutRow

                    required property CommandState modelData

                    visible: shortcutRow.modelData.shortcut !== ""
                    width: parent ? parent.width : 0
                    height: shortcutRow.modelData.shortcut !== "" ? Theme.size.helpCardRow : 0

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width - keycaps.width - Theme.space.sm
                        textFormat: Text.PlainText
                        text: shortcutRow.modelData.title
                        color: Theme.colors.textSecondary
                        font: Theme.type.small.font
                        elide: Text.ElideRight
                    }

                    Row {
                        id: keycaps

                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Theme.size.kbdGap

                        Repeater {
                            model: home.capsOf(shortcutRow.modelData)

                            Keycap {
                                required property string modelData

                                text: modelData
                            }
                        }
                    }
                }
            }
        }

        SmallCard {
            objectName: "helpTours"
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.horizontalStretchFactor: 4
            Layout.alignment: Qt.AlignTop
            title: qsTr("Tours")

            Repeater {
                model: home.tours

                delegate: LineButton {
                    required property var modelData

                    objectName: "helpTour"
                    iconName: "play"
                    iconColor: Theme.colors.accentText
                    text: modelData.name
                    onClicked: home.tourWanted(modelData.key)
                }
            }
        }
    }

    Text {
        visible: !home.searching
        width: parent.width
        topPadding: Theme.space.xl
        bottomPadding: Theme.space.sm + Theme.space.xxs
        textFormat: Text.PlainText
        text: qsTr("Guides")
        color: Theme.colors.textPrimary
        font: Theme.type.head.font
        Accessible.role: Accessible.Heading
    }

    GridLayout {
        visible: !home.searching
        width: parent.width
        columns: home.across
        columnSpacing: Theme.space.md
        rowSpacing: Theme.space.md
        uniformCellWidths: true
        uniformCellHeights: true

        Repeater {
            model: home.guides

            delegate: T.AbstractButton {
                id: guide

                required property var modelData
                readonly property bool faq: guide.modelData.layout === "faq"
                readonly property string drawing: home.drawn[guide.modelData.slug] ?? ""

                objectName: "helpGuideCard"
                Layout.fillWidth: true
                Layout.fillHeight: true
                implicitHeight: guideBody.y + guideBody.implicitHeight
                hoverEnabled: true
                focusPolicy: Qt.StrongFocus
                onClicked: home.linkActivated("help:" + guide.modelData.slug)

                Accessible.role: Accessible.Link
                Accessible.name: guide.modelData.title ?? ""
                Accessible.description: guide.modelData.summary ?? ""

                background: Item {
                    Shadows {
                        anchors.fill: parent
                        radius: Theme.radius.helpCard
                        specs: guide.hovered ? Theme.glass.cardHoverShadow : Theme.glass.cardShadow
                    }

                    Rectangle {
                        id: guideFace

                        anchors.fill: parent
                        radius: Theme.radius.helpCard
                        color: guide.hovered ? Theme.glass.cardHover : Theme.glass.card
                        clip: true

                        Rectangle {
                            width: parent.width
                            height: Theme.size.helpCardArt
                            topLeftRadius: guideFace.radius
                            topRightRadius: guideFace.radius
                            color: Theme.glass.well

                            HelpIllustration {
                                anchors.fill: parent
                                visible: guide.drawing !== ""
                                kind: guide.drawing
                            }

                            HelpArtHome {
                                anchors.centerIn: parent
                                visible: guide.drawing === ""
                                kind: guide.modelData.slug
                            }
                        }
                    }

                    FocusRing {
                        visible: guide.visualFocus
                        baseRadius: Theme.radius.helpCard
                    }
                }

                contentItem: Item {
                    Column {
                        id: guideBody

                        objectName: "guideBody"
                        x: Theme.space.md + Theme.space.xxs
                        y: Theme.size.helpCardArt + Theme.space.md
                        width: parent.width - 2 * x
                        bottomPadding: Theme.space.sm

                        Row {
                            width: parent.width
                            spacing: Theme.space.sm

                            Tile {
                                anchors.verticalCenter: parent.verticalCenter
                                small: true
                                iconName: guide.modelData.icon ?? ""
                                tone: guide.modelData.tile ?? "slate"
                            }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                width: parent.width - Theme.size.tileSmall - parent.spacing
                                textFormat: Text.PlainText
                                text: guide.modelData.title ?? ""
                                color: Theme.colors.textPrimary
                                font: Theme.type.head.font
                                elide: Text.ElideRight
                            }
                        }

                        Text {
                            width: parent.width
                            topPadding: Theme.space.sm - Theme.space.xxs
                            textFormat: Text.PlainText
                            text: guide.modelData.summary ?? ""
                            color: Theme.colors.textSecondary
                            font: Theme.type.cap.font
                            lineHeight: Theme.size.helpSummaryLine
                            lineHeightMode: Text.FixedHeight
                            wrapMode: Text.Wrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                        }

                        Text {
                            width: parent.width
                            topPadding: Theme.space.sm
                            textFormat: Text.PlainText
                            text: guide.faq
                                  ? qsTr("%n question(s)", "", guide.modelData.count ?? 0) + " · "
                                    + qsTr("%n group(s)", "", guide.modelData.groups ?? 0)
                                  : qsTr("%n section(s)", "", guide.modelData.count ?? 0) + " · "
                                    + qsTr("About %n min", "", guide.modelData.minutes ?? 1)
                            color: Theme.colors.textTertiary
                            font: Theme.type.cap.figures
                        }
                    }
                }
            }
        }
    }
}
