pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import "HelpRich.js" as HelpRich

Text {
    id: rich

    property string html
    property int lineSize: Theme.type.prose.lineHeight
    readonly property string plain: HelpRich.plain(rich.html)
    readonly property color codeFill: Qt.tint(Theme.colors.bgRaised, Theme.colors.statePress)

    textFormat: Text.RichText
    text: HelpRich.html(rich.html, Theme.colors, Theme.type.monoFamily, rich.codeFill)
    wrapMode: Text.Wrap
    color: Theme.colors.textSecondary
    linkColor: Theme.colors.accentText
    font.pixelSize: Theme.type.prose.size
    lineHeight: rich.lineSize
    lineHeightMode: Text.FixedHeight
    readonly property var links: HelpRich.links(rich.html)
    Accessible.role: Accessible.StaticText
    Accessible.name: rich.plain

    Repeater {
        model: rich.links

        delegate: Item {
            id: link

            required property var modelData

            width: 1
            height: 1
            Accessible.role: Accessible.Link
            Accessible.name: link.modelData.label
            Accessible.onPressAction: rich.linkActivated(link.modelData.target)
        }
    }

    HoverHandler {
        cursorShape: rich.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor
    }
}
