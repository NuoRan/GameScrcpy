pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons

Column {
    id: article

    property var shown: ({})
    readonly property string layout: article.shown.layout ?? "guide"
    readonly property bool faq: article.layout === "faq"
    readonly property bool reference: article.layout === "reference"
    readonly property bool codeTitle: article.reference && /^[A-Za-z_$][\w$]*$/.test(article.shown.title ?? "")
    readonly property var functions: (article.shown.blocks ?? []).filter(block => block.kind === "function")
    readonly property var previousEntry: (article.shown.previous?.slug ?? "") !== "" ? article.shown.previous
                                       : article.reference || (article.shown.slug ?? "") === "" ? ({})
                                       : ({ slug: "", home: true, title: qsTr("Help home") })
    readonly property var nextEntry: article.shown.next ?? ({})
    readonly property bool hasNeighbour: (article.previousEntry.slug ?? "") !== "" || article.previousEntry.home === true
                                         || (article.nextEntry.slug ?? "") !== ""

    signal linkActivated(string link)
    signal anchorRegistered(string anchor)

    function target(anchor: string): Item {
        return article.faq ? faqView.target(anchor) : body.target(anchor)
    }

    function find(anchor: string): Item {
        return article.faq ? null : body.find(anchor)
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

    HelpBlocks {
        id: body

        objectName: "helpBlocks"
        visible: !article.faq
        width: parent.width
        content: ({ key: article.shown.slug ?? "", blocks: article.faq ? [] : article.shown.blocks ?? [] })
        baseUrl: article.shown.baseUrl ?? ""
        onLinkActivated: link => article.linkActivated(link)
        onAnchorRegistered: anchor => article.anchorRegistered(anchor)
    }

    HelpFaq {
        id: faqView

        visible: article.faq
        width: parent.width
        categories: article.faq ? article.shown.categories ?? [] : []
        onLinkActivated: link => article.linkActivated(link)
        onAnchorRegistered: anchor => article.anchorRegistered(anchor)
    }

    Item {
        width: parent.width
        visible: article.hasNeighbour
        height: article.hasNeighbour ? Theme.space.x4 + neighbours.height : 0

        Item {
            id: neighbours

            y: Theme.space.x4
            width: parent.width
            height: Math.max(previous.implicitHeight, next.implicitHeight)

            Neighbour {
                id: previous

                width: (parent.width - Theme.space.md) / 2
                height: parent.height
                entry: article.previousEntry
                onClicked: article.linkActivated("help:" + (previous.entry.slug ?? ""))
            }

            Neighbour {
                id: next

                x: parent.width - width
                width: (parent.width - Theme.space.md) / 2
                height: parent.height
                after: true
                entry: article.nextEntry
                onClicked: article.linkActivated("help:" + (next.entry.slug ?? ""))
            }
        }
    }
}
