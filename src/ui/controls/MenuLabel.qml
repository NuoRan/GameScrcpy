import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme

T.MenuItem {
    id: control

    enabled: false
    activeFocusOnTab: false
    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: implicitContentHeight + topPadding + bottomPadding
    height: visible || parent === null || !parent.visible ? implicitHeight : 0
    leftPadding: Theme.size.menuItemPadding
    rightPadding: Theme.size.menuItemPadding
    topPadding: Theme.space.sm
    bottomPadding: Theme.space.xs

    Accessible.role: Accessible.StaticText
    Accessible.name: control.text

    contentItem: Text {
        textFormat: Text.PlainText
        text: control.text
        font: Theme.type.micro.font
        color: Theme.colors.textTertiary
        elide: Text.ElideRight
    }

    background: null
}
