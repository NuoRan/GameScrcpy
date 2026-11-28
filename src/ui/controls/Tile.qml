import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Icons

Rectangle {
    id: tile

    property string iconName
    property string iconPath
    property string tone: "slate"
    property color ink: Theme.toneInk(tile.tone)
    property bool large: false
    property bool huge: false
    property bool small: false

    readonly property int side: huge ? Theme.size.tileHuge : large ? Theme.size.tileLarge
                                : small ? Theme.size.tileSmall : Theme.size.tile

    implicitWidth: tile.side
    implicitHeight: tile.side
    radius: huge ? Theme.radius.tileHuge : large ? Theme.radius.tileLarge : small ? Theme.radius.tileSmall : Theme.radius.tile
    color: Theme.toneFill(tile.tone)

    Icon {
        anchors.centerIn: parent
        name: tile.iconName
        customPath: tile.iconPath
        size: tile.huge ? Theme.size.iconHuge : tile.large ? Theme.size.iconLarge
              : tile.small ? Theme.size.iconSmall : Theme.size.iconTile
        color: tile.ink
    }
}
