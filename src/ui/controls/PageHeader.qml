import QtQuick
import GameScrcpy.Theme

Item {
    id: header

    property string title
    property string summary
    property bool tabular: true
    default property alias actions: actionRow.data

    implicitWidth: titles.implicitWidth + actionRow.implicitWidth + Theme.space.md
    implicitHeight: Math.max(titles.implicitHeight, actionRow.implicitHeight)

    Column {
        id: titles

        anchors.left: parent.left
        anchors.right: actionRow.left
        anchors.rightMargin: Theme.space.md
        anchors.bottom: parent.bottom
        spacing: Theme.space.xxs

        Text {
            objectName: "pageTitle"
            width: parent.width
            topPadding: Theme.type.display.above
            bottomPadding: Theme.type.display.below
            textFormat: Text.PlainText
            text: header.title
            color: Theme.colors.textPrimary
            font: Theme.type.display.font
            lineHeightMode: Text.FixedHeight
            lineHeight: Theme.type.display.lineHeight
            elide: Text.ElideRight
            Accessible.role: Accessible.Heading
            Accessible.name: text
        }

        Text {
            objectName: "pageSummary"
            width: parent.width
            visible: text !== ""
            topPadding: Theme.type.smallLine.above
            bottomPadding: Theme.type.smallLine.below
            textFormat: Text.PlainText
            text: header.summary
            color: Theme.colors.textTertiary
            font: header.tabular ? Theme.type.smallLine.figures : Theme.type.smallLine.font
            lineHeightMode: Text.FixedHeight
            lineHeight: Theme.type.smallLine.lineHeight
            elide: Text.ElideRight
        }
    }

    Row {
        id: actionRow

        anchors.right: parent.right
        anchors.bottom: parent.bottom
        spacing: Theme.space.md
    }
}
