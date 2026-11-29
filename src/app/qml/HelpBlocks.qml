pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQml.Models
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons

Column {
    id: blocks

    property var content: ({ key: "", blocks: [] })
    property url baseUrl
    property var targets: new Map()
    property var tabTargets: new Map()

    property var tabMemory: ({})
    property bool virtualized: false
    property real blockX: 0

    readonly property alias blockModel: blocksModel

    signal linkActivated(string link)
    signal anchorRegistered(string anchor)

    function register(anchor: string, item: Item) {
        if (anchor === "")
            return
        blocks.targets.set(anchor, item)
        blocks.anchorRegistered(anchor)
    }

    function forget(anchor: string, item: Item) {
        if (blocks.targets.get(anchor) === item)
            blocks.targets.delete(anchor)
    }

    function registerTabs(tabs: var, item: Item) {
        for (const tab of tabs) {
            blocks.register(tab.anchor, item)
            blocks.tabTargets.set(tab.anchor, item)
        }
    }

    function forgetTabs(tabs: var, item: Item) {
        for (const tab of tabs) {
            blocks.forget(tab.anchor, item)
            if (blocks.tabTargets.get(tab.anchor) === item)
                blocks.tabTargets.delete(tab.anchor)
        }
    }

    function target(anchor: string): Item {
        const tabs = blocks.tabTargets.get(anchor)
        if (tabs !== undefined)
            tabs.select(anchor)
        return blocks.targets.get(anchor) ?? null
    }

    function find(anchor: string): Item {
        return blocks.targets.get(anchor) ?? null
    }

    function tabKey(tabs: var): string {
        return blocks.content.key + "/" + ((tabs && tabs.length > 0 && tabs[0].anchor) || "")
    }

    function rememberTab(tabs: var, current: int) {
        blocks.tabMemory[blocks.tabKey(tabs)] = current
    }

    function recallTab(tabs: var): int {
        const saved = blocks.tabMemory[blocks.tabKey(tabs)]
        return saved === undefined ? 0 : saved
    }

    function copy(text: string) {
        clipboard.text = text
        clipboard.selectAll()
        clipboard.copy()
        clipboard.deselect()
    }

    TextEdit {
        id: clipboard

        visible: false
        textFormat: TextEdit.PlainText
    }

    component Heading: Item {
        id: heading

        required property var modelData
        required property int index
        readonly property bool major: (heading.modelData.level ?? 2) === 2
        readonly property int gap: heading.index === 0 ? Theme.space.lg
                                 : heading.major ? Theme.size.helpMajorGap : Theme.space.xxl + Theme.space.xs

        signal linkActivated(string link)

        objectName: "helpHeading"
        implicitHeight: heading.gap + headingRow.implicitHeight + Theme.space.xxs

        Accessible.role: Accessible.Heading
        Accessible.name: heading.modelData.text ?? ""

        Row {
            id: headingRow

            y: heading.gap
            width: parent.width
            spacing: Theme.space.sm + Theme.space.xxs

            HelpText {
                id: headingText

                width: Math.min(implicitWidth, headingRow.width - (note.text !== "" ? note.implicitWidth + headingRow.spacing : 0))
                html: heading.modelData.html ?? ""
                color: Theme.colors.textPrimary
                font: heading.major ? TypeFace.font(Theme.type.textStack, Theme.type.title.size + 1, Font.DemiBold, 0, false)
                                    : Theme.type.sub.font
                lineSize: heading.major ? Theme.type.title.lineHeight + Theme.space.xxs : Theme.type.sub.lineHeight
                onLinkActivated: link => heading.linkActivated(link)
            }

            Text {
                id: note

                anchors.baseline: headingText.baseline
                visible: text !== ""
                textFormat: Text.PlainText
                text: heading.modelData.note ?? ""
                color: Theme.colors.textTertiary
                font: Theme.type.capMedium.font
            }
        }
    }

    component Paragraph: HelpText {
        id: paragraph

        required property var modelData

        topPadding: Theme.space.sm + Theme.space.xxs
        html: paragraph.modelData.html ?? ""
    }

    component LinkCard: Item {
        id: linkCard

        required property var modelData

        signal linkActivated(string link)

        implicitHeight: Theme.space.md + Theme.space.xxs + linkButton.height

        T.AbstractButton {
            id: linkButton

            objectName: "helpLinkCard"
            y: linkCard.implicitHeight - height
            width: Math.min(linkCard.width, Theme.size.helpArticle)
            height: linkRow.implicitHeight + 2 * Theme.space.md
            hoverEnabled: true
            focusPolicy: Qt.StrongFocus
            onClicked: linkCard.linkActivated(linkCard.modelData.target)

            Accessible.role: Accessible.Link
            Accessible.name: linkCard.modelData.label ?? ""

            background: Rectangle {
                id: linkFace

                radius: Theme.radius.xl - Theme.space.xxs
                color: "transparent"
                border.width: Theme.size.stroke
                border.color: linkButton.hovered ? Theme.colors.strokeStrong : Theme.colors.strokeDefault

                StateLayer {
                    anchors.fill: parent
                    radius: linkFace.radius
                    hovered: linkButton.hovered
                    pressed: linkButton.down
                }

                FocusRing {
                    visible: linkButton.visualFocus
                    baseRadius: linkFace.radius
                }
            }

            contentItem: Item {
                Row {
                    id: linkRow

                    x: Theme.space.md + Theme.space.xxs
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - 2 * x
                    spacing: Theme.space.md

                    Tile {
                        anchors.verticalCenter: parent.verticalCenter
                        iconName: linkCard.modelData.icon ?? "circle-help"
                        tone: linkCard.modelData.tile ?? "amber"
                    }

                    Column {
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width - Theme.size.tile - Theme.size.iconSmall - 2 * parent.spacing
                        spacing: Theme.space.xxs

                        Text {
                            width: parent.width
                            visible: text !== ""
                            textFormat: Text.PlainText
                            text: linkCard.modelData.lead ?? ""
                            color: Theme.colors.textTertiary
                            font: Theme.type.cap.font
                            elide: Text.ElideRight
                        }

                        Text {
                            width: parent.width
                            textFormat: Text.PlainText
                            text: linkCard.modelData.label ?? ""
                            color: Theme.colors.textPrimary
                            font: Theme.type.rowTitle.font
                            elide: Text.ElideRight
                        }
                    }

                    Icon {
                        anchors.verticalCenter: parent.verticalCenter
                        name: "chevron-right"
                        size: Theme.size.iconSmall
                        color: Theme.colors.textTertiary
                    }
                }
            }
        }
    }

    component Steps: Item {
        id: stepsBlock

        required property var modelData
        readonly property var items: stepsBlock.modelData.items ?? []
        readonly property var art: stepsBlock.modelData.figure ?? ({})
        readonly property var names: stepsBlock.art.names ?? []
        readonly property bool framed: stepsBlock.names.length > 0 && stepFigure.known
        readonly property bool wide: stepsBlock.framed && stepFigure.implicitWidth > Theme.size.helpStepsArt
        property int chosen: -1
        readonly property int keyStep: Math.min(Math.max(0, stepsBlock.art.focus ?? 0), stepsBlock.items.length - 1)
        readonly property int shown: !stepsBlock.framed ? -1
                                   : stepsBlock.chosen >= 0 ? stepsBlock.chosen : stepsBlock.keyStep
        readonly property real pad: Theme.space.lg

        signal linkActivated(string link)

        implicitHeight: Theme.space.md + stepsCard.height

        Item {
            id: stepsCard

            y: Theme.space.md
            width: stepsBlock.width
            height: !stepsBlock.framed ? stepList.implicitHeight
                    : stepsBlock.wide ? artPanel.height + stepList.implicitHeight + 3 * stepsBlock.pad
                    : Math.max(stepList.implicitHeight, artPanel.height) + 2 * stepsBlock.pad

            GlassPanel {
                anchors.fill: parent
                visible: stepsBlock.framed
                level: GlassPanel.Card
                radius: Theme.radius.lg
            }

            Rectangle {
                id: artPanel

                visible: stepsBlock.framed
                x: stepsBlock.wide ? stepsBlock.pad : stepsCard.width - width - stepsBlock.pad
                y: stepsBlock.pad
                width: stepsBlock.wide ? stepsCard.width - 2 * stepsBlock.pad : Theme.size.helpStepsArt
                height: stepsBlock.wide ? figureBox.height + 2 * Theme.space.lg : Theme.size.helpStepsArtHeight
                radius: Theme.radius.lg
                color: Theme.glass.well

                Item {
                    id: figureBox

                    readonly property real fit: Math.min(1, (artPanel.width - 2 * Theme.space.lg) / Math.max(1, stepFigure.implicitWidth),
                                                         stepsBlock.wide ? 1 : (artPanel.height - 2 * Theme.space.lg)
                                                                              / Math.max(1, stepFigure.implicitHeight))

                    anchors.centerIn: parent
                    width: stepFigure.implicitWidth * figureBox.fit
                    height: stepFigure.implicitHeight * figureBox.fit

                    HelpFigure {
                        id: stepFigure

                        width: implicitWidth
                        height: implicitHeight
                        transformOrigin: Item.TopLeft
                        scale: figureBox.fit
                        name: stepsBlock.names.length > 0
                              ? stepsBlock.names[Math.min(Math.max(stepsBlock.shown, 0), stepsBlock.names.length - 1)] : ""
                        Accessible.name: stepsBlock.art.caption ?? ""
                    }
                }
            }

            HelpSteps {
                id: stepList

                x: stepsBlock.framed ? stepsBlock.pad : 0
                y: !stepsBlock.framed ? 0 : stepsBlock.wide ? artPanel.height + 2 * stepsBlock.pad : stepsBlock.pad
                width: !stepsBlock.framed ? stepsCard.width
                     : stepsBlock.wide ? stepsCard.width - 2 * stepsBlock.pad
                     : stepsCard.width - Theme.size.helpStepsArt - 3 * stepsBlock.pad
                items: stepsBlock.items
                interactive: stepsBlock.framed
                current: stepsBlock.shown
                onPicked: index => stepsBlock.chosen = index
                onLinkActivated: link => stepsBlock.linkActivated(link)
            }
        }
    }

    component Bullets: Column {
        id: bullets

        required property var modelData

        signal linkActivated(string link)

        topPadding: Theme.space.sm + Theme.space.xxs
        spacing: Theme.space.xs

        Repeater {
            model: bullets.modelData.items ?? []

            delegate: Item {
                id: bullet

                required property string modelData

                width: bullets.width
                height: bulletText.implicitHeight

                Rectangle {
                    x: Theme.space.xs
                    y: (Theme.type.helpProse.lineHeight - height) / 2
                    width: Theme.size.pillDot - 1
                    height: width
                    radius: width / 2
                    color: Theme.colors.textTertiary
                }

                HelpText {
                    id: bulletText

                    x: Theme.space.lg + Theme.space.xxs
                    width: parent.width - x
                    html: bullet.modelData
                    onLinkActivated: link => bullets.linkActivated(link)
                }
            }
        }
    }

    component Choices: Item {
        id: choices

        required property var modelData
        readonly property var items: choices.modelData.items ?? []
        readonly property var tones: ["azure", "teal", "amber", "lime", "rose", "orange"]

        signal linkActivated(string link)

        implicitHeight: Theme.space.lg + choiceGrid.implicitHeight

        GridLayout {
            id: choiceGrid

            y: Theme.space.lg
            width: Math.min(choices.width, Theme.size.helpArticle)
            columns: choices.items.length === 2 || choices.items.length === 4 ? 2 : 3
            columnSpacing: Theme.space.md
            rowSpacing: Theme.space.md
            uniformCellWidths: true
            uniformCellHeights: true

            Repeater {
                model: choices.items

                delegate: Rectangle {
                    id: choice

                    required property var modelData
                    required property int index

                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    implicitHeight: choiceColumn.implicitHeight + 2 * Theme.space.lg
                    radius: Theme.radius.xl
                    color: Theme.colors.bgOverlay
                    border.width: Theme.size.stroke
                    border.color: Theme.colors.strokeSubtle

                    Column {
                        id: choiceColumn

                        x: Theme.space.lg
                        y: Theme.space.lg
                        width: parent.width - 2 * Theme.space.lg
                        spacing: Theme.space.xs

                        Tile {
                            iconName: choice.modelData.icon ?? ""
                            tone: choices.tones[choice.index % choices.tones.length]
                        }

                        HelpText {
                            width: parent.width
                            topPadding: Theme.space.sm
                            html: choice.modelData.title ?? ""
                            color: Theme.colors.textPrimary
                            font: Theme.type.label.font
                            lineSize: Theme.type.title.lineHeight - Theme.space.sm + Theme.space.xxs
                            onLinkActivated: link => choices.linkActivated(link)
                        }

                        HelpText {
                            width: parent.width
                            html: choice.modelData.html ?? ""
                            color: Theme.colors.textTertiary
                            font: Theme.type.small.font
                            lineSize: Theme.type.cap.lineHeight + 3
                            onLinkActivated: link => choices.linkActivated(link)
                        }
                    }
                }
            }
        }
    }

    component Callout: Item {
        id: callout

        required property var modelData
        readonly property string tone: callout.modelData.tone ?? "note"
        readonly property color ink: callout.tone === "warning" ? Theme.colors.warningText
                                   : callout.tone === "tip" ? Theme.colors.infoText : Theme.colors.textSecondary
        readonly property var action: callout.modelData.action ?? ({})

        signal linkActivated(string link)

        implicitHeight: Theme.space.md + calloutBox.height

        Accessible.role: Accessible.Note
        Accessible.name: calloutTitle.plain

        Rectangle {
            id: calloutBox

            y: Theme.space.md
            width: callout.width
            height: calloutRow.implicitHeight + 2 * Theme.size.bannerPaddingV
            radius: Theme.radius.lg
            color: callout.tone === "warning" ? Theme.glass.bannerWarn
                 : callout.tone === "tip" ? Theme.glass.bannerInfo : Theme.glass.card

            Row {
                id: calloutRow

                x: Theme.size.bannerPaddingH
                y: Theme.size.bannerPaddingV
                width: parent.width - 2 * Theme.size.bannerPaddingH
                spacing: Theme.space.sm + Theme.space.xxs

                Icon {
                    y: Theme.space.xxs
                    name: callout.tone === "warning" ? "alert" : callout.tone === "tip" ? "sparkles" : "info"
                    color: callout.ink
                }

                Column {
                    width: parent.width - Theme.size.icon - parent.spacing
                           - (calloutAction.visible ? calloutAction.width + parent.spacing : 0)
                    spacing: Theme.space.xxs

                    HelpText {
                        id: calloutTitle

                        visible: (callout.modelData.title ?? "") !== ""
                        width: parent.width
                        html: callout.modelData.title ?? ""
                        color: Theme.colors.textPrimary
                        font: Theme.type.strong13.font
                        lineSize: Theme.type.helpProse.lineHeight
                        onLinkActivated: link => callout.linkActivated(link)
                    }

                    HelpText {
                        visible: (callout.modelData.html ?? "") !== ""
                        width: parent.width
                        html: callout.modelData.html ?? ""
                        font: Theme.type.small.font
                        lineSize: Theme.type.small.lineHeight
                        onLinkActivated: link => callout.linkActivated(link)
                    }
                }

                Button {
                    id: calloutAction

                    objectName: "helpCalloutAction"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: (callout.action.target ?? "") !== ""
                    small: true
                    text: callout.action.label ?? ""
                    onClicked: callout.linkActivated(callout.action.target)
                }
            }
        }
    }

    component Table: Item {
        id: table

        required property var modelData
        readonly property var header: table.modelData.header ?? []
        readonly property var rows: table.modelData.rows ?? []
        readonly property var shares: {
            const count = Math.max(1, table.header.length)
            if (count === 2)
                return [0.3, 0.7]
            if (count === 3)
                return [0.2, 0.24, 0.56]
            return Array(count).fill(1 / count)
        }

        signal linkActivated(string link)

        implicitHeight: Theme.space.md + Theme.space.xxs + tableFrame.height

        Rectangle {
            id: tableFrame

            y: Theme.space.md + Theme.space.xxs
            width: Math.min(table.width, Theme.size.helpArticle)
            height: tableColumn.implicitHeight
            radius: Theme.radius.lg
            color: "transparent"
            border.width: Theme.size.stroke
            border.color: Theme.colors.strokeDefault
            clip: true

            Column {
                id: tableColumn

                width: parent.width

                Rectangle {
                    width: parent.width
                    height: headerRow.implicitHeight
                    color: Theme.colors.stateHover

                    Row {
                        id: headerRow

                        Repeater {
                            model: table.header

                            delegate: Item {
                                id: headerCell

                                required property string modelData
                                required property int index

                                width: tableColumn.width * table.shares[headerCell.index]
                                height: headerText.implicitHeight + 2 * Theme.space.sm + Theme.space.xxs

                                HelpText {
                                    id: headerText

                                    x: Theme.space.md + Theme.space.xxs
                                    y: Theme.space.sm + Theme.space.xxs
                                    width: parent.width - 2 * x
                                    html: headerCell.modelData
                                    color: Theme.colors.textTertiary
                                    font: Theme.type.capStrong.font
                                    lineSize: Theme.type.cap.lineHeight
                                }
                            }
                        }
                    }
                }

                Repeater {
                    model: table.rows

                    delegate: Item {
                        id: tableRow

                        required property var modelData

                        width: tableColumn.width
                        height: cells.implicitHeight

                        Rectangle {
                            width: parent.width
                            height: Theme.size.stroke
                            color: Theme.colors.strokeSubtle
                        }

                        Row {
                            id: cells

                            Repeater {
                                model: tableRow.modelData

                                delegate: Item {
                                    id: cell

                                    required property string modelData
                                    required property int index

                                    width: tableColumn.width * (table.shares[cell.index] ?? 0)
                                    height: cellText.implicitHeight + 2 * Theme.space.sm + Theme.space.xxs

                                    HelpText {
                                        id: cellText

                                        x: Theme.space.md + Theme.space.xxs
                                        y: Theme.space.sm + Theme.space.xxs
                                        width: parent.width - 2 * x
                                        html: cell.modelData
                                        color: cell.index === 0 ? Theme.colors.textPrimary : Theme.colors.textSecondary
                                        font: cell.index === 0 ? Theme.type.label.font : Theme.type.text13.font
                                        lineSize: Theme.type.body.lineHeight
                                        onLinkActivated: link => table.linkActivated(link)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    component Keys: Item {
        id: keys

        required property var modelData

        signal linkActivated(string link)

        implicitHeight: Theme.space.md + Theme.space.xxs + keysFrame.height

        Rectangle {
            id: keysFrame

            y: Theme.space.md + Theme.space.xxs
            width: Math.min(keys.width, Theme.size.helpProse)
            height: keysColumn.implicitHeight
            radius: Theme.radius.lg
            color: "transparent"
            border.width: Theme.size.stroke
            border.color: Theme.colors.strokeDefault

            Column {
                id: keysColumn

                width: parent.width

                Repeater {
                    model: keys.modelData.items ?? []

                    delegate: Item {
                        id: keyRow

                        required property var modelData
                        required property int index

                        width: keysColumn.width
                        height: Math.max(Theme.size.listRow + Theme.space.sm, keyText.implicitHeight + 2 * Theme.space.sm)

                        Rectangle {
                            visible: keyRow.index > 0
                            width: parent.width
                            height: Theme.size.stroke
                            color: Theme.colors.strokeSubtle
                        }

                        Row {
                            x: Theme.space.md + Theme.space.xxs
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: Theme.space.xs

                            Repeater {
                                model: keyRow.modelData.keys ?? []

                                Keycap {
                                    required property string modelData

                                    large: true
                                    text: modelData
                                }
                            }
                        }

                        HelpText {
                            id: keyText

                            x: Theme.size.scopeName - Theme.space.xl
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width - x - Theme.space.md
                            html: keyRow.modelData.html ?? ""
                            font: Theme.type.text13.font
                            lineSize: Theme.type.body.lineHeight
                            onLinkActivated: link => keys.linkActivated(link)
                        }
                    }
                }
            }
        }
    }

    component Code: Item {
        id: code

        required property var modelData
        property bool copied: false

        signal copyRequested(string text)

        implicitHeight: Theme.space.md + codeBox.height

        Rectangle {
            id: codeBox

            y: Theme.space.md
            width: code.width
            height: codeHead.height + codeBody.height
            radius: Theme.radius.thumb
            color: Theme.glass.codeBg
            clip: true

            Item {
                id: codeHead

                width: parent.width
                height: Theme.size.buttonTiny + Theme.space.sm

                Row {
                    x: Theme.space.md
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Theme.space.sm - Theme.space.xxs

                    Icon {
                        anchors.verticalCenter: parent.verticalCenter
                        name: "code"
                        size: Theme.size.iconSmall
                        color: Theme.colors.textTertiary
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: (code.modelData.title ?? "") !== "" ? code.modelData.title
                            : (code.modelData.language ?? "") === "ts" ? "TypeScript"
                            : (code.modelData.language ?? "") === "js" ? "JavaScript"
                            : (code.modelData.language ?? "") !== "" ? code.modelData.language : qsTr("Command")
                        color: Theme.colors.textTertiary
                        font: Theme.type.cap.font
                    }
                }

                Button {
                    objectName: "helpCopy"
                    anchors.right: parent.right
                    anchors.rightMargin: Theme.space.xs
                    anchors.verticalCenter: parent.verticalCenter
                    tiny: true
                    tone: "ghost"
                    iconName: code.copied ? "check" : "copy"
                    text: code.copied ? qsTr("Copied") : qsTr("Copy")
                    onClicked: {
                        code.copyRequested(code.modelData.text ?? "")
                        code.copied = true
                    }
                }
            }

            Flickable {
                id: codeBody

                y: codeHead.height
                width: parent.width
                height: codeText.implicitHeight + Theme.space.sm + Theme.space.xxs
                contentWidth: codeText.implicitWidth + 2 * Theme.space.md
                contentHeight: height
                flickableDirection: Flickable.HorizontalFlick
                boundsBehavior: Flickable.StopAtBounds
                interactive: contentWidth > width
                clip: true

                T.ScrollBar.horizontal: ScrollBar {}

                HelpText {
                    id: codeText

                    x: Theme.space.md
                    wrapMode: Text.NoWrap
                    html: code.modelData.html ?? ""
                    color: Theme.colors.textPrimary
                    font: Theme.type.helpCode.font
                    lineSize: Theme.type.helpCode.lineHeight
                }
            }
        }
    }

    component Figure: Item {
        id: figureBlock

        required property var modelData
        readonly property var names: figureBlock.modelData.names ?? []
        readonly property var legend: figureBlock.modelData.legend ?? []
        readonly property string caption: figureBlock.modelData.caption ?? ""

        implicitHeight: Theme.space.lg + figurePanel.height
                        + (figureCaption.visible ? figureCaption.implicitHeight + Theme.space.sm : 0)
                        + (legendGrid.visible ? legendGrid.implicitHeight + Theme.space.sm : 0)

        Rectangle {
            id: figurePanel

            readonly property real fit: Math.min(1, (width - 2 * Theme.space.lg) / Math.max(1, figureArt.implicitWidth))

            y: Theme.space.lg
            width: Math.min(figureBlock.width, Theme.size.helpArticle)
            height: figureArt.implicitHeight * figurePanel.fit + 2 * Theme.space.lg
            radius: Theme.radius.xl
            color: Theme.colors.bgSunken
            border.width: Theme.size.stroke
            border.color: Theme.colors.strokeSubtle
            clip: true

            HelpFigure {
                id: figureArt

                x: (figurePanel.width - implicitWidth * figurePanel.fit) / 2
                y: Theme.space.lg
                width: implicitWidth
                height: implicitHeight
                transformOrigin: Item.TopLeft
                scale: figurePanel.fit
                name: figureBlock.names[Math.min(figureBlock.modelData.focus ?? 0, figureBlock.names.length - 1)] ?? ""
                Accessible.name: figureBlock.caption
            }
        }

        Text {
            id: figureCaption

            anchors.top: figurePanel.bottom
            anchors.topMargin: Theme.space.sm
            width: Math.min(figureBlock.width, Theme.size.helpProse)
            visible: figureBlock.legend.length === 0 && /[。.！？!?]$/.test(text)
            textFormat: Text.PlainText
            text: figureBlock.caption
            color: Theme.colors.textTertiary
            font: Theme.type.small.font
            lineHeight: Theme.type.cap.lineHeight + 3
            lineHeightMode: Text.FixedHeight
            wrapMode: Text.Wrap
        }

        Grid {
            id: legendGrid

            readonly property int across: figureBlock.legend.length === 3 ? 3 : 2

            anchors.top: figurePanel.bottom
            anchors.topMargin: Theme.space.sm
            visible: figureBlock.legend.length > 0
            width: figurePanel.width
            columns: legendGrid.across
            rows: Math.ceil(figureBlock.legend.length / legendGrid.across)
            flow: legendGrid.across === 2 ? Grid.TopToBottom : Grid.LeftToRight
            columnSpacing: Theme.space.xxl + Theme.space.xs

            Repeater {
                model: figureBlock.legend

                delegate: Item {
                    id: legendItem

                    required property var modelData
                    required property int index

                    width: (legendGrid.width - (legendGrid.across - 1) * legendGrid.columnSpacing) / legendGrid.across
                    height: legendText.implicitHeight + 2 * Theme.space.md

                    Rectangle {
                        visible: legendGrid.across === 2
                        width: parent.width
                        height: Theme.size.stroke
                        color: Theme.colors.strokeSubtle
                    }

                    Row {
                        y: Theme.space.md
                        width: parent.width
                        spacing: Theme.space.md

                        Rectangle {
                            width: Theme.size.helpMarker
                            height: width
                            radius: width / 2
                            color: Theme.colors.accent

                            Text {
                                anchors.centerIn: parent
                                textFormat: Text.PlainText
                                text: legendItem.index + 1
                                color: Theme.colors.textOnAccent
                                font: Theme.type.capBold.figures
                            }
                        }

                        Rectangle {
                            id: legendIcon

                            visible: (legendItem.modelData.icon ?? "") !== ""
                            width: Theme.size.tile + Theme.space.xxs
                            height: width
                            radius: Theme.radius.md
                            color: Theme.colors.bgElevated
                            border.width: Theme.size.stroke
                            border.color: Theme.colors.strokeDefault

                            Icon {
                                anchors.centerIn: parent
                                name: legendItem.modelData.icon ?? ""
                                size: Theme.size.iconSmall
                                color: Theme.colors.textSecondary
                            }
                        }

                        Column {
                            id: legendText

                            width: parent.width - Theme.size.helpMarker - parent.spacing
                                   - (legendIcon.visible ? legendIcon.width + parent.spacing : 0)
                            spacing: Theme.space.xxs

                            HelpText {
                                width: parent.width
                                html: legendItem.modelData.title ?? ""
                                color: Theme.colors.textPrimary
                                font: Theme.type.rowTitle.font
                                lineSize: Theme.type.body.lineHeight
                            }

                            HelpText {
                                width: parent.width
                                visible: (legendItem.modelData.html ?? "") !== ""
                                html: legendItem.modelData.html ?? ""
                                color: Theme.colors.textTertiary
                                font: Theme.type.small.font
                                lineSize: Theme.type.cap.lineHeight + 3
                            }
                        }
                    }
                }
            }
        }
    }

    component Setup: Item {
        id: setupBlock

        required property var modelData

        signal linkActivated(string link)

        implicitHeight: Theme.space.lg + setupCard.height

        HelpSetupCard {
            id: setupCard

            y: Theme.space.lg
            width: Math.min(setupBlock.width, Theme.size.helpArticle)
            height: implicitHeight
            onLinkActivated: link => setupBlock.linkActivated(link)
        }
    }

    component Picture: Item {
        id: picture

        required property var modelData
        property url baseUrl

        implicitHeight: Theme.space.lg + image.height

        Image {
            id: image

            y: Theme.space.lg
            width: Math.min(picture.width, implicitWidth)
            height: implicitWidth > 0 ? width * implicitHeight / implicitWidth : 0
            fillMode: Image.PreserveAspectFit
            source: (picture.modelData.source ?? "") !== "" ? Qt.url(picture.baseUrl.toString() + picture.modelData.source) : Qt.url("")
            Accessible.role: Accessible.Graphic
            Accessible.name: picture.modelData.caption ?? ""
        }
    }

    component Tabs: Item {
        id: tabsBlock

        required property var modelData
        readonly property var tabs: tabsBlock.modelData.tabs ?? []
        property int current: 0
        readonly property var shown: tabsBlock.tabs[Math.min(tabsBlock.current, tabsBlock.tabs.length - 1)] ?? ({})

        signal linkActivated(string link)
        signal copyRequested(string text)

        function select(anchor: string) {
            const at = tabsBlock.tabs.findIndex(tab => tab.anchor === anchor)
            if (at >= 0)
                tabsBlock.current = at
        }

        implicitHeight: Theme.space.xl + switcher.height + tabBody.implicitHeight

        Row {
            id: switcher

            y: Theme.space.xl
            spacing: Theme.space.sm - Theme.space.xxs

            Repeater {
                model: tabsBlock.tabs

                delegate: FilterChip {
                    id: tabChip

                    required property var modelData
                    required property int index

                    objectName: "helpTab"
                    iconName: tabChip.modelData.icon ?? ""
                    text: tabChip.modelData.title ?? ""
                    selected: tabChip.index === tabsBlock.current
                    onClicked: tabsBlock.current = tabChip.index
                }
            }
        }

        Column {
            id: tabBody

            y: switcher.y + switcher.height
            width: tabsBlock.width

            Repeater {
                model: tabsBlock.shown.blocks ?? []

                delegate: DelegateChooser {
                    role: "kind"

                    DelegateChoice {
                        roleValue: "paragraph"

                        Paragraph {
                            width: Math.min(tabBody.width, Theme.size.helpProse)
                            onLinkActivated: link => tabsBlock.linkActivated(link)
                        }
                    }
                    DelegateChoice {
                        roleValue: "link"

                        LinkCard {
                            width: tabBody.width
                            onLinkActivated: link => tabsBlock.linkActivated(link)
                        }
                    }
                    DelegateChoice {
                        roleValue: "steps"

                        Steps {
                            width: tabBody.width
                            onLinkActivated: link => tabsBlock.linkActivated(link)
                        }
                    }
                    DelegateChoice {
                        roleValue: "bullets"

                        Bullets {
                            width: Math.min(tabBody.width, Theme.size.helpProse)
                            onLinkActivated: link => tabsBlock.linkActivated(link)
                        }
                    }
                    DelegateChoice {
                        roleValue: "callout"

                        Callout {
                            width: tabBody.width
                            onLinkActivated: link => tabsBlock.linkActivated(link)
                        }
                    }
                    DelegateChoice {
                        roleValue: "figure"

                        Figure {
                            width: tabBody.width
                        }
                    }
                    DelegateChoice {
                        roleValue: "code"

                        Code {
                            width: tabBody.width
                            onCopyRequested: text => tabsBlock.copyRequested(text)
                        }
                    }
                    DelegateChoice {
                        roleValue: "table"

                        Table {
                            width: tabBody.width
                            onLinkActivated: link => tabsBlock.linkActivated(link)
                        }
                    }
                }
            }
        }
    }

    component FunctionCard: Item {
        id: fn

        required property var modelData
        property bool open: true
        readonly property var params: fn.modelData.params ?? []
        readonly property var failures: fn.modelData.failures ?? []
        readonly property string stability: {
            switch (fn.modelData.stability ?? "") {
            case "stable":
                return qsTr("Stable")
            case "experimental":
                return qsTr("Experimental")
            case "deprecated":
                return qsTr("Deprecated")
            default:
                return fn.modelData.stability ?? ""
            }
        }

        signal linkActivated(string link)
        signal copyRequested(string text)

        objectName: "helpFunction"
        implicitHeight: Theme.space.md + fnCard.height

        Item {
            id: fnCard

            y: Theme.space.md
            width: fn.width
            height: fnColumn.implicitHeight

            GlassPanel {
                anchors.fill: parent
                level: GlassPanel.Card
                radius: Theme.radius.helpCard
            }

            Column {
                id: fnColumn

                width: parent.width
                bottomPadding: fn.open ? Theme.space.lg : 0

                T.AbstractButton {
                    id: fnHead

                    width: parent.width
                    height: fnTitle.implicitHeight + Theme.space.lg + (fn.open ? 0 : Theme.space.lg)
                    hoverEnabled: true
                    onClicked: fn.open = !fn.open

                    Accessible.role: Accessible.Button
                    Accessible.name: fn.modelData.title ?? ""

                    background: Item {
                        FocusRing {
                            visible: fnHead.visualFocus
                            baseRadius: Theme.radius.helpCard
                        }
                    }

                    contentItem: Item {
                        Row {
                            x: Theme.size.settingRowPaddingH
                            y: Theme.space.lg
                            width: parent.width - x - fnChevron.width - 2 * Theme.size.settingRowPaddingH
                            spacing: Theme.space.sm

                            Text {
                                id: fnTitle

                                anchors.verticalCenter: parent.verticalCenter
                                width: Math.min(implicitWidth, parent.width - fnBadge.width - parent.spacing)
                                textFormat: Text.PlainText
                                text: fn.modelData.title ?? ""
                                color: Theme.colors.textPrimary
                                font: Theme.type.monoHead.font
                                elide: Text.ElideRight
                            }

                            Chip {
                                id: fnBadge

                                anchors.verticalCenter: parent.verticalCenter
                                visible: fn.stability !== ""
                                tone: (fn.modelData.stability ?? "") === "stable" ? "ok" : "warn"
                                text: (fn.modelData.since ?? "") !== "" ? qsTr("%1 · API %2").arg(fn.stability).arg(fn.modelData.since)
                                                                         : fn.stability
                            }
                        }

                        Icon {
                            id: fnChevron

                            anchors.right: parent.right
                            anchors.rightMargin: Theme.size.settingRowPaddingH
                            y: Theme.space.lg + (fnTitle.implicitHeight - height) / 2
                            name: fn.open ? "cu" : "cd"
                            color: Theme.colors.textTertiary
                        }
                    }
                }

                Column {
                    x: Theme.size.settingRowPaddingH
                    width: parent.width - 2 * x
                    visible: fn.open

                    HelpText {
                        width: parent.width
                        visible: (fn.modelData.html ?? "") !== ""
                        topPadding: Theme.space.sm - Theme.space.xxs
                        html: fn.modelData.html ?? ""
                        font: Theme.type.cap.font
                        lineSize: Theme.type.cap.lineHeight
                        onLinkActivated: link => fn.linkActivated(link)
                    }

                    Item {
                        width: parent.width
                        height: Theme.space.sm + Theme.space.xxs
                    }

                    Rectangle {
                        width: parent.width
                        visible: (fn.modelData.signatureHtml ?? "") !== ""
                        height: signature.implicitHeight + 2 * (Theme.space.sm + Theme.space.xxs)
                        radius: Theme.radius.thumb
                        color: Theme.glass.codeBg
                        clip: true

                        HelpText {
                            id: signature

                            x: Theme.space.md
                            y: Theme.space.sm + Theme.space.xxs
                            width: parent.width - 2 * x
                            wrapMode: Text.Wrap
                            html: (fn.modelData.signatureHtml ?? "").replace(/,&nbsp;/g, ", ")
                            color: Theme.colors.textPrimary
                            font: Theme.type.mono.font
                            lineSize: Theme.size.helpSignatureLine
                        }
                    }

                    Column {
                        id: paramColumn

                        width: parent.width
                        topPadding: Theme.space.sm + Theme.space.xxs
                        visible: fn.params.length > 0 || (fn.modelData.returns ?? "") !== ""

                        Repeater {
                            model: fn.params.concat((fn.modelData.returns ?? "") !== ""
                                                    ? [{ name: qsTr("Returns"), type: "", html: fn.modelData.returns, returns: true }]
                                                    : [])

                            delegate: Item {
                                id: param

                                required property var modelData

                                width: paramColumn.width
                                height: Math.max(paramName.implicitHeight, paramText.implicitHeight)
                                        + 2 * (Theme.space.sm - Theme.space.xxs / 2)

                                Rectangle {
                                    width: parent.width
                                    height: Theme.size.stroke
                                    color: Theme.glass.divider
                                }

                                Column {
                                    id: paramName

                                    x: Theme.space.xs
                                    y: Theme.space.sm - Theme.space.xxs / 2
                                    width: Theme.size.helpParamName - Theme.space.xs

                                    Text {
                                        width: parent.width
                                        textFormat: Text.PlainText
                                        text: param.modelData.name ?? ""
                                        color: Theme.colors.textPrimary
                                        font: param.modelData.returns === true ? Theme.type.small.font : Theme.type.mono.font
                                        elide: Text.ElideRight
                                    }
                                }

                                Text {
                                    id: paramType

                                    x: Theme.size.helpParamName
                                    y: Theme.space.sm - Theme.space.xxs / 2
                                    width: Theme.size.helpParamType
                                    textFormat: Text.PlainText
                                    text: (param.modelData.type ?? "") + (param.modelData.optional === true ? qsTr(" · optional") : "")
                                    color: Theme.colors.infoText
                                    font: Theme.type.mono.font
                                    wrapMode: Text.Wrap
                                }

                                HelpText {
                                    id: paramText

                                    x: paramType.x + paramType.width
                                    y: Theme.space.sm - Theme.space.xxs / 2
                                    width: parent.width - x
                                    html: param.modelData.html ?? ""
                                    font: Theme.type.small.font
                                    lineSize: Theme.type.small.lineHeight
                                    onLinkActivated: link => fn.linkActivated(link)
                                }
                            }
                        }
                    }

                    HelpText {
                        width: parent.width
                        visible: (fn.modelData.extra ?? "") !== ""
                        topPadding: Theme.space.sm
                        html: fn.modelData.extra ?? ""
                        color: Theme.colors.textTertiary
                        font: Theme.type.cap.font
                        lineSize: Theme.type.cap.lineHeight
                    }

                    Column {
                        id: failureColumn

                        width: parent.width
                        topPadding: Theme.space.sm + Theme.space.xxs
                        spacing: Theme.space.sm - Theme.space.xxs
                        visible: fn.failures.length > 0

                        Repeater {
                            model: fn.failures

                            delegate: Row {
                                id: failure

                                required property var modelData

                                width: failureColumn.width
                                spacing: Theme.space.sm

                                Chip {
                                    visible: (failure.modelData.code ?? "") !== ""
                                    tone: "bad"
                                    text: failure.modelData.code ?? ""
                                }

                                HelpText {
                                    width: failure.width - x
                                    html: [failure.modelData.html ?? "", failure.modelData.fix ?? ""]
                                          .filter(part => part !== "").join(" · ")
                                    font: Theme.type.cap.font
                                    lineSize: Theme.size.chip
                                }
                            }
                        }
                    }

                    Code {
                        width: parent.width
                        visible: (fn.modelData.example ?? "") !== ""
                        modelData: ({ kind: "code", language: "ts", title: qsTr("Example"), text: fn.modelData.example ?? "",
                                      html: fn.modelData.exampleHtml ?? "" })
                        onCopyRequested: text => fn.copyRequested(text)
                    }
                }
            }
        }
    }

    DelegateModel {
        id: blocksModel

        model: blocks.content.blocks

        delegate: DelegateChooser {
            role: "kind"

            DelegateChoice {
                roleValue: "heading"

                Heading {
                    id: headingBlock

                    transform: Translate { x: blocks.blockX }
                    width: blocks.width
                    onLinkActivated: link => blocks.linkActivated(link)
                    Component.onCompleted: blocks.register(headingBlock.modelData.anchor ?? "", headingBlock)
                    Component.onDestruction: blocks.forget(headingBlock.modelData.anchor ?? "", headingBlock)
                }
            }
            DelegateChoice {
                roleValue: "paragraph"

                Paragraph {
                    transform: Translate { x: blocks.blockX }
                    width: Math.min(blocks.width, Theme.size.helpProse)
                    onLinkActivated: link => blocks.linkActivated(link)
                }
            }
            DelegateChoice {
                roleValue: "link"

                LinkCard {
                    transform: Translate { x: blocks.blockX }
                    width: blocks.width
                    onLinkActivated: link => blocks.linkActivated(link)
                }
            }
            DelegateChoice {
                roleValue: "steps"

                Steps {
                    transform: Translate { x: blocks.blockX }
                    width: blocks.width
                    onLinkActivated: link => blocks.linkActivated(link)
                }
            }
            DelegateChoice {
                roleValue: "bullets"

                Bullets {
                    transform: Translate { x: blocks.blockX }
                    width: Math.min(blocks.width, Theme.size.helpProse)
                    onLinkActivated: link => blocks.linkActivated(link)
                }
            }
            DelegateChoice {
                roleValue: "choices"

                Choices {
                    transform: Translate { x: blocks.blockX }
                    width: blocks.width
                    onLinkActivated: link => blocks.linkActivated(link)
                }
            }
            DelegateChoice {
                roleValue: "callout"

                Callout {
                    transform: Translate { x: blocks.blockX }
                    width: blocks.width
                    onLinkActivated: link => blocks.linkActivated(link)
                }
            }
            DelegateChoice {
                roleValue: "table"

                Table {
                    transform: Translate { x: blocks.blockX }
                    width: blocks.width
                    onLinkActivated: link => blocks.linkActivated(link)
                }
            }
            DelegateChoice {
                roleValue: "keys"

                Keys {
                    transform: Translate { x: blocks.blockX }
                    width: blocks.width
                    onLinkActivated: link => blocks.linkActivated(link)
                }
            }
            DelegateChoice {
                roleValue: "code"

                Code {
                    transform: Translate { x: blocks.blockX }
                    width: blocks.width
                    onCopyRequested: text => blocks.copy(text)
                }
            }
            DelegateChoice {
                roleValue: "figure"

                Figure {
                    transform: Translate { x: blocks.blockX }
                    width: blocks.width
                }
            }
            DelegateChoice {
                roleValue: "setup"

                Setup {
                    transform: Translate { x: blocks.blockX }
                    width: blocks.width
                    onLinkActivated: link => blocks.linkActivated(link)
                }
            }
            DelegateChoice {
                roleValue: "image"

                Picture {
                    transform: Translate { x: blocks.blockX }
                    width: blocks.width
                    baseUrl: blocks.baseUrl
                }
            }
            DelegateChoice {
                roleValue: "tabs"

                Tabs {
                    id: tabsBlock

                    transform: Translate { x: blocks.blockX }
                    width: blocks.width
                    onLinkActivated: link => blocks.linkActivated(link)
                    onCopyRequested: text => blocks.copy(text)
                    Component.onCompleted: {
                        blocks.registerTabs(tabsBlock.tabs, tabsBlock)
                        tabsBlock.current = blocks.recallTab(tabsBlock.tabs)
                    }
                    Component.onDestruction: blocks.forgetTabs(tabsBlock.tabs, tabsBlock)
                    onCurrentChanged: blocks.rememberTab(tabsBlock.tabs, tabsBlock.current)
                }
            }
            DelegateChoice {
                roleValue: "function"

                FunctionCard {
                    id: functionBlock

                    transform: Translate { x: blocks.blockX }
                    width: blocks.width
                    onLinkActivated: link => blocks.linkActivated(link)
                    onCopyRequested: text => blocks.copy(text)
                    Component.onCompleted: blocks.register(functionBlock.modelData.anchor ?? "", functionBlock)
                    Component.onDestruction: blocks.forget(functionBlock.modelData.anchor ?? "", functionBlock)
                }
            }
            DelegateChoice {
                roleValue: "spacer"

                Item {
                    width: blocks.width
                    height: 0
                }
            }
        }
    }

    Repeater {
        model: blocks.virtualized ? null : blocksModel
    }
}
