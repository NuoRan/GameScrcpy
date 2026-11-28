pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons

Item {
    id: row

    property string title
    property string description
    property string note
    property string highlight
    property var keys: []
    property var phoneMarks: []
    property bool overridden: false
    property string resetText: qsTr("Reset")
    property bool divider: row.parent !== null && row.parent.visibleChildren.length > 1
                           && row.parent.visibleChildren[0] !== row
    property bool nested: false
    property bool wide: false
    property bool stack: false
    property bool compact: false
    property bool headless: false
    property bool blocked: false
    default property alias control: trailing.data
    property alias below: belowArea.data
    property alias tag: tagArea.data

    readonly property int inset: compact ? 0 : Theme.size.settingRowPaddingH
    readonly property int lead: blocked ? 0 : nested ? Theme.size.settingNest : inset
    readonly property int padding: compact ? Theme.size.settingCompactPaddingV : Theme.size.settingRowPaddingV
    readonly property int baseHeight: compact ? Theme.size.settingCompact : blocked ? Theme.size.settingBlockRow
                                                                                   : Theme.size.settingRow
    readonly property bool stacked: !headless && (stack || belowArea.visibleChildren.length > 0)
    readonly property real controlWidth: compact ? trailing.implicitWidth
                                                 : wide ? Theme.size.settingControlWide : Theme.size.settingControl
    readonly property real headHeight: headless ? 0 : stack ? texts.implicitHeight
                                                            : Math.max(texts.implicitHeight, trailing.implicitHeight)

    signal resetRequested()
    signal markActivated(var mark)

    function marked(text: string, query: string): string {
        const lower = text.toLowerCase()
        const hit = new Array(text.length).fill(false)
        for (const term of query.toLowerCase().split(/\s+/)) {
            if (term === "")
                continue
            for (let at = lower.indexOf(term); at >= 0; at = lower.indexOf(term, at + 1))
                hit.fill(true, at, at + term.length)
        }
        const entities = { "&": "&amp;", "<": "&lt;", ">": "&gt;", "\"": "&quot;" }
        let result = ""
        for (let i = 0; i < text.length; ++i) {
            if (hit[i] && (i === 0 || !hit[i - 1]))
                result += "<font color=\"" + Theme.colors.accentText.toString() + "\">"
            result += entities[text[i]] ?? text[i]
            if (hit[i] && (i === text.length - 1 || !hit[i + 1]))
                result += "</font>"
        }
        return result
    }

    implicitWidth: lead + texts.implicitWidth + Theme.space.lg + (stack ? 0 : controlWidth) + inset
    implicitHeight: headless
                    ? Theme.space.xs + trailing.implicitHeight + Theme.space.lg
                    : stacked
                    ? row.padding + headHeight + Theme.space.md - Theme.space.xxs
                      + (stack ? trailing.implicitHeight : 0) + (belowArea.visibleChildren.length > 0 ? belowArea.implicitHeight : 0)
                      + row.padding
                    : Math.max(row.baseHeight, headHeight + 2 * row.padding)

    Accessible.role: Accessible.Grouping
    Accessible.name: title
    Accessible.description: description

    Rectangle {
        visible: row.divider
        width: row.width
        height: Theme.size.stroke
        color: Theme.glass.divider
    }

    Column {
        id: texts

        visible: !row.headless
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: row.lead
        anchors.rightMargin: row.stack ? row.inset : row.inset + Math.max(row.controlWidth, trailing.width) + Theme.space.lg
        y: row.stacked ? row.padding + (row.headHeight - height) / 2 : (row.height - height) / 2
        spacing: Theme.space.xxs

        Row {
            id: headRow

            spacing: Theme.space.xs + Theme.space.xxs

            Text {
                id: titleText

                objectName: "title"
                anchors.verticalCenter: parent.verticalCenter
                width: Math.max(0, Math.min(implicitWidth, texts.width - (headExtras.implicitWidth > 0
                                                                         ? headExtras.implicitWidth + headRow.spacing : 0)))
                text: row.highlight === "" ? row.title : row.marked(row.title, row.highlight)
                textFormat: row.highlight === "" ? Text.PlainText : Text.StyledText
                elide: Text.ElideRight
                color: Theme.colors.textPrimary
                font: Theme.type.rowTitle.font
                lineHeightMode: Text.FixedHeight
                lineHeight: Theme.type.rowTitle.lineHeight
                Accessible.ignored: true
            }

            Row {
                id: headExtras

                anchors.verticalCenter: parent.verticalCenter
                spacing: headRow.spacing

                Row {
                    objectName: "keys"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: row.keys.length > 0
                    spacing: Theme.size.kbdGap

                    Repeater {
                        model: row.keys

                        delegate: Keycap {
                            required property string modelData

                            text: modelData
                        }
                    }
                }

                InfoButton {
                    objectName: "info"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: row.description !== ""
                    title: row.title
                    info: row.description
                }

                Repeater {
                    model: row.phoneMarks

                    delegate: T.AbstractButton {
                        id: mark

                        required property var modelData

                        objectName: "settingMark"
                        anchors.verticalCenter: parent.verticalCenter
                        implicitWidth: markRow.implicitWidth + 2 * Theme.size.settingOverridePadding
                        implicitHeight: Theme.size.settingOverride
                        hoverEnabled: true
                        text: mark.modelData.text ?? ""
                        Accessible.name: mark.text
                        onClicked: row.markActivated(mark.modelData)

                        background: Rectangle {
                            radius: height / 2
                            color: mark.hovered ? Theme.colors.accentLine : Theme.colors.accentSubtle
                        }

                        contentItem: Item {
                            Row {
                                id: markRow

                                anchors.centerIn: parent
                                spacing: Theme.space.xs

                                Icon {
                                    anchors.verticalCenter: parent.verticalCenter
                                    name: "phone"
                                    color: Theme.colors.accentText
                                }

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    textFormat: Text.PlainText
                                    text: mark.text
                                    color: Theme.colors.accentText
                                    font: Theme.type.elevenMedium.font
                                }
                            }
                        }
                    }
                }

                Row {
                    id: tagArea

                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Theme.space.xs

                    Button {
                        objectName: "reset"
                        anchors.verticalCenter: parent.verticalCenter
                        visible: row.overridden
                        tone: "ghost"
                        tiny: true
                        iconName: "reset"
                        text: row.resetText
                        onClicked: {
                            if (activeFocus)
                                nextItemInFocusChain(true)?.forceActiveFocus(Qt.TabFocusReason)
                            row.resetRequested()
                        }
                    }
                }
            }
        }


        Text {
            objectName: "note"
            visible: row.note !== ""
            width: parent.width
            textFormat: Text.PlainText
            text: row.note
            color: Theme.colors.textTertiary
            font: Theme.type.cap.font
            wrapMode: Text.Wrap
            Accessible.role: Accessible.StaticText
            Accessible.name: row.note
        }
    }

    RowLayout {
        id: trailing

        x: row.stack || row.headless ? row.lead : row.width - row.inset - width
        y: row.headless ? Theme.space.xs
           : row.stack ? row.padding + row.headHeight + Theme.space.md - Theme.space.xxs
                     : row.stacked ? row.padding + (row.headHeight - height) / 2 : (row.height - height) / 2
        width: row.stack || row.headless ? row.width - row.lead - row.inset : implicitWidth
        spacing: Theme.space.sm
    }

    Column {
        id: belowArea

        x: row.lead
        y: row.padding + row.headHeight + Theme.space.md - Theme.space.xxs
           + (row.stack ? trailing.implicitHeight + Theme.space.md - Theme.space.xxs : 0)
        width: row.width - row.lead - row.inset
        spacing: Theme.space.sm
    }
}
