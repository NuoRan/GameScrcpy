import QtQuick
import GameScrcpy.Theme

Item {
    id: label

    property string text
    property real leftPadding: Theme.size.dialogPadding
    property real topPadding: Theme.space.xs
    property real bottomPadding: Theme.space.xs + Theme.space.xxs

    implicitWidth: leftPadding + caption.implicitWidth
    implicitHeight: topPadding + caption.implicitHeight + bottomPadding

    Accessible.role: Accessible.Heading
    Accessible.name: label.text

    Text {
        id: caption

        x: label.leftPadding
        y: label.topPadding
        width: label.width - label.leftPadding
        textFormat: Text.PlainText
        text: label.text
        font: Theme.type.micro.font
        color: Theme.colors.textTertiary
        elide: Text.ElideRight
        Accessible.ignored: true
    }
}
