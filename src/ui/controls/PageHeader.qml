import QtQuick
import QtQuick.Layouts
import GameScrcpy.Theme

Item {
    id: header

    property string title
    property string summary
    default property alias actions: actionRow.data

    implicitWidth: titles.implicitWidth + actionRow.implicitWidth + Theme.space.lg
    implicitHeight: Math.max(titles.implicitHeight, actionRow.implicitHeight)

    Column {
        id: titles

        anchors.left: parent.left
        anchors.right: actionRow.left
        anchors.rightMargin: Theme.space.lg
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.space.xxs

        Text {
            objectName: "pageTitle"
            width: parent.width
            textFormat: Text.PlainText
            text: header.title
            color: Theme.colors.textPrimary
            font.pixelSize: Theme.type.display.size
            font.weight: Theme.type.display.weight
            elide: Text.ElideRight
            Accessible.role: Accessible.Heading
            Accessible.name: text
        }

        Text {
            objectName: "pageSummary"
            width: parent.width
            visible: text !== ""
            textFormat: Text.PlainText
            text: header.summary
            color: Theme.colors.textTertiary
            font.pixelSize: Theme.type.caption.size
            font.features: ({ "tnum": 1 })
            elide: Text.ElideRight
        }
    }

    Row {
        id: actionRow

        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.space.sm
    }
}
