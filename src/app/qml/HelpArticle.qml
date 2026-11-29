pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons

ListView {
    id: article

    property var shown: ({})
    property string problem: ""
    property real readable: Theme.size.helpArticle
    property HelpFaq faqView: null
    property real lastHeaderHeight: 0
    readonly property string layout: article.shown.layout ?? "guide"
    readonly property bool faq: article.layout === "faq"
    readonly property bool reference: article.layout === "reference"
    readonly property bool codeTitle: article.reference && /^[A-Za-z_$][\w$]*$/.test(article.shown.title ?? "")
    readonly property var functions: (article.shown.blocks ?? []).filter(block => block.kind === "function")
    readonly property var previousEntry: (article.shown.previous?.slug ?? "") !== "" ? article.shown.previous
                                       : article.reference || (article.shown.slug ?? "") === "" ? ({})
                                       : ({ slug: "", home: true, title: qsTr("Help home") })
    readonly property var nextEntry: article.shown.next ?? ({})
    readonly property var entries: article.faq ? [] : (article.shown.blocks ?? [])
    readonly property var blank: [({ kind: "spacer" })]
    property var kept: ({ slug: "", blocks: [] })
    readonly property bool showing: article.visible && (article.shown.slug ?? "") !== ""
    readonly property var blocks: {
        if (!article.showing)
            return article.kept.blocks.length > 0 ? article.kept.blocks : article.blank
        return article.entries.length > 0 ? article.entries : article.blank
    }
    readonly property string blocksKey: article.showing ? (article.shown.slug ?? "") : article.kept.slug
    readonly property real pad: Theme.size.helpPadH
    readonly property real proseWidth: Math.max(0, Math.min(article.width - 2 * article.pad, article.readable))
    readonly property var anchorMap: article.mapAnchors(article.blocks)
    readonly property real headerHeight: article.headerItem === null ? 0 : article.headerItem.height

    signal linkActivated(string link)
    signal anchorRegistered(string anchor)

    clip: true
    boundsBehavior: Flickable.StopAtBounds
    cacheBuffer: Theme.space.x4 * 2
    model: body.blockModel

    onEntriesChanged: {
        if (article.entries.length > 0)
            article.kept = ({ slug: article.shown.slug ?? "", blocks: article.entries })
    }

    T.ScrollBar.vertical: ScrollBar {}

    onHeaderHeightChanged: {
        if (Math.abs(article.contentY + article.lastHeaderHeight) < Theme.space.xxs)
            article.contentY = -article.headerHeight
        article.lastHeaderHeight = article.headerHeight
    }

    function mapAnchors(list: var): var {
        const map = new Map()
        const blocks = list ?? []
        for (let index = 0; index < blocks.length; ++index) {
            const block = blocks[index]
            if ((block.anchor ?? "") !== "")
                map.set(block.anchor, { block: index, tab: -1 })
            if (block.kind !== "tabs")
                continue
            const tabs = block.tabs ?? []
            for (let tab = 0; tab < tabs.length; ++tab) {
                if ((tabs[tab].anchor ?? "") !== "")
                    map.set(tabs[tab].anchor, { block: index, tab: tab })
            }
        }
        return map
    }

    function anchorIndex(anchor: string): int {
        const known = article.anchorMap.get(anchor)
        return known === undefined ? -1 : known.block
    }

    function located(anchor: string): bool {
        return article.showing && !article.faq && article.anchorMap.has(anchor)
    }

    function target(anchor: string): Item {
        if (article.faq)
            return article.faqView === null ? null : article.faqView.target(anchor)
        const known = article.anchorMap.get(anchor)
        if (known === undefined)
            return body.find(anchor)
        if (known.tab >= 0)
            body.rememberTab(article.blocks[known.block].tabs, known.tab)
        article.positionViewAtIndex(known.block, ListView.Beginning)
        const item = body.target(anchor)
        if (item !== null)
            article.showItem(item)
        return item
    }

    function find(anchor: string): Item {
        return article.faq ? null : body.find(anchor)
    }

    function showItem(item: Item) {
        article.contentY = item.mapToItem(article.contentItem, 0, 0).y - Theme.space.md
    }

    function toTop() {
        article.contentY = -article.headerHeight
    }

    header: Component {
        Column {
            transform: Translate { x: article.pad }
            width: article.proseWidth
            topPadding: Theme.space.xxl

            Text {
                objectName: "helpArticleProblem"
                visible: article.problem !== ""
                width: parent.width
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: article.problem
                color: Theme.colors.warningText
                font: Theme.type.text13.font
                bottomPadding: Theme.space.md
            }

            Text {
                objectName: "helpBreadcrumb"
                width: parent.width
                visible: !article.faq
                textFormat: Text.PlainText
                text: [qsTr("Help"), article.shown.group ?? ""].filter(part => part !== "").join(" › ")
                elide: Text.ElideRight
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }

            Text {
                objectName: "helpTitle"
                width: parent.width
                topPadding: Theme.space.sm - Theme.space.xxs
                textFormat: Text.PlainText
                text: article.shown.title ?? ""
                wrapMode: Text.Wrap
                color: Theme.colors.textPrimary
                font: article.codeTitle ? Theme.type.monoDisplay.font : Theme.type.display.font
                Accessible.role: Accessible.Heading
            }

            HelpText {
                objectName: "helpLead"
                visible: html !== ""
                width: parent.width
                topPadding: Theme.space.sm
                bottomPadding: Theme.space.sm
                html: article.shown.lead ?? ""
                color: Theme.colors.textSecondary
                font: Theme.type.lead.font
                lineSize: Theme.type.lead.lineHeight
                onLinkActivated: link => article.linkActivated(link)
            }

            Flow {
                width: parent.width
                topPadding: article.shown.lead ? 0 : Theme.space.sm
                spacing: Theme.space.sm - Theme.space.xxs

                Repeater {
                    model: article.shown.meta ?? []

                    delegate: Chip {
                        required property var modelData

                        iconName: modelData.icon ?? ""
                        text: modelData.text ?? ""
                    }
                }

                Chip {
                    visible: !article.reference && !article.faq
                    text: qsTr("About %n min", "", article.shown.minutes ?? 1)
                }

                Chip {
                    visible: article.reference && article.functions.length > 0
                    text: qsTr("%n function(s)", "", article.functions.length)
                }
            }

            Item {
                width: parent.width
                visible: (article.shown.hero ?? "") !== ""
                height: (article.shown.hero ?? "") !== "" ? heroPanel.height + Theme.space.md : 0

                Rectangle {
                    id: heroPanel

                    readonly property real fit: Math.min(1, (width - 2 * Theme.space.xl) / Math.max(1, heroArt.implicitWidth))

                    y: Theme.space.md
                    width: parent.width
                    height: heroArt.implicitHeight * heroPanel.fit + 2 * Theme.space.lg
                    radius: Theme.radius.lg
                    color: Theme.glass.well
                    clip: true

                    HelpFigure {
                        id: heroArt

                        x: (heroPanel.width - implicitWidth * heroPanel.fit) / 2
                        y: Theme.space.lg
                        width: implicitWidth
                        height: implicitHeight
                        transformOrigin: Item.TopLeft
                        scale: heroPanel.fit
                        name: article.shown.hero ?? ""
                    }
                }
            }

            HelpFaq {
                id: faqBody

                visible: article.faq
                width: parent.width
                categories: article.faq ? article.shown.categories ?? [] : []
                onLinkActivated: link => article.linkActivated(link)
                onAnchorRegistered: anchor => article.anchorRegistered(anchor)
                Component.onCompleted: article.faqView = faqBody
                Component.onDestruction: {
                    if (article.faqView === faqBody)
                        article.faqView = null
                }
            }

            Neighbours {
                visible: article.faq
                width: parent.width
                previousEntry: article.previousEntry
                nextEntry: article.nextEntry
                onLinkActivated: link => article.linkActivated(link)
            }
        }
    }

    footer: Component {
        Column {
            transform: Translate { x: article.pad }
            width: article.proseWidth
            bottomPadding: Theme.space.x4

            Neighbours {
                visible: !article.faq
                width: parent.width
                previousEntry: article.previousEntry
                nextEntry: article.nextEntry
                onLinkActivated: link => article.linkActivated(link)
            }
        }
    }

    HelpBlocks {
        id: body

        objectName: "helpBlocks"
        visible: false
        width: article.proseWidth
        virtualized: true
        blockX: article.pad
        content: ({ key: article.blocksKey, blocks: article.blocks })
        baseUrl: article.shown.baseUrl ?? ""
        onLinkActivated: link => article.linkActivated(link)
    }


    component Neighbour: T.AbstractButton {
        id: neighbour

        property var entry: ({})
        property bool after: false

        visible: (neighbour.entry.slug ?? "") !== "" || neighbour.entry.home === true
        implicitHeight: neighbourColumn.implicitHeight + 2 * Theme.space.md
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus

        Accessible.role: Accessible.Link
        Accessible.name: neighbourTitle.text

        background: Item {
            GlassPanel {
                anchors.fill: parent
                level: GlassPanel.Card
                radius: Theme.radius.lg
                hovered: neighbour.hovered
            }

            FocusRing {
                visible: neighbour.visualFocus
                baseRadius: Theme.radius.lg
            }
        }

        contentItem: Item {
            Column {
                id: neighbourColumn

                x: Theme.space.md + Theme.space.xxs
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - 2 * x
                spacing: Theme.space.xxs

                Text {
                    width: parent.width
                    horizontalAlignment: neighbour.after ? Text.AlignRight : Text.AlignLeft
                    textFormat: Text.PlainText
                    text: neighbour.after ? qsTr("Next") : qsTr("Previous")
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                }

                Row {
                    anchors.right: neighbour.after ? parent.right : undefined
                    spacing: Theme.space.sm
                    layoutDirection: neighbour.after ? Qt.RightToLeft : Qt.LeftToRight

                    Icon {
                        anchors.verticalCenter: parent.verticalCenter
                        name: neighbour.after ? "cr" : "chevron-left"
                        color: Theme.colors.textSecondary
                    }

                    Text {
                        id: neighbourTitle

                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: neighbour.entry.title ?? ""
                        color: Theme.colors.textPrimary
                        font: Theme.type.label.font
                    }
                }
            }
        }
    }

    component Neighbours: Item {
        id: neighbours

        property var previousEntry: ({})
        property var nextEntry: ({})

        readonly property bool available: (neighbours.previousEntry.slug ?? "") !== ""
                                           || neighbours.previousEntry.home === true
                                           || (neighbours.nextEntry.slug ?? "") !== ""

        signal linkActivated(string link)

        visible: neighbours.available
        height: neighbours.available ? Theme.space.x4 + row.height : 0

        Item {
            id: row

            y: Theme.space.x4
            width: parent.width
            height: Math.max(previous.implicitHeight, next.implicitHeight)

            Neighbour {
                id: previous

                width: (parent.width - Theme.space.md) / 2
                height: parent.height
                entry: neighbours.previousEntry
                onClicked: neighbours.linkActivated("help:" + (previous.entry.slug ?? ""))
            }

            Neighbour {
                id: next

                x: parent.width - width
                width: (parent.width - Theme.space.md) / 2
                height: parent.height
                after: true
                entry: neighbours.nextEntry
                onClicked: neighbours.linkActivated("help:" + (next.entry.slug ?? ""))
            }
        }
    }
}
