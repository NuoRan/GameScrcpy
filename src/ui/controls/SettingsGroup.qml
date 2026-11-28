import QtQuick
import QtQuick.Layouts
import GameScrcpy.Theme

ColumnLayout {
    id: group

    property string title
    property string subtitle
    property string iconName
    property string tone: "slate"
    default property alias rows: list.data
    property alias actions: actionRow.data

    Layout.fillWidth: true
    spacing: 0

    Accessible.role: Accessible.Grouping
    Accessible.name: group.title

    GlassPanel {
        Layout.fillWidth: true
        implicitHeight: (group.title !== "" ? head.implicitHeightWithPadding : 0) + list.implicitHeight
        level: GlassPanel.Card

        RowLayout {
            id: head

            x: Theme.size.settingRowPaddingH
            y: Theme.space.md + Theme.space.xxs
            width: parent.width - 2 * Theme.size.settingRowPaddingH
            visible: group.title !== ""
            spacing: Theme.space.md - Theme.space.xxs

            readonly property real implicitHeightWithPadding: implicitHeight + Theme.space.md + Theme.space.xxs + Theme.space.md - Theme.space.xxs

            Tile {
                visible: group.iconName !== ""
                small: true
                iconName: group.iconName
                tone: group.tone
            }

            Text {
                objectName: "groupTitle"
                textFormat: Text.PlainText
                text: group.title
                color: Theme.colors.textPrimary
                font: Theme.type.groupTitle.font
                lineHeightMode: Text.FixedHeight
                lineHeight: Theme.type.groupTitle.lineHeight
                elide: Text.ElideRight
                Accessible.role: Accessible.Heading
                Accessible.name: group.title
            }

            Text {
                visible: group.subtitle !== ""
                textFormat: Text.PlainText
                text: group.subtitle
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
                elide: Text.ElideRight
            }

            Item {
                Layout.fillWidth: true
            }

            Row {
                id: actionRow

                spacing: Theme.space.xs
            }
        }

        Column {
            id: list

            y: group.title !== "" ? head.implicitHeightWithPadding : 0
            width: parent.width
        }
    }
}
