import QtQuick
import GameScrcpy.Theme

Item {
    property string tier: "always"
    property bool available: true
    property bool placed: true
    property bool capsule: true

    implicitWidth: Theme.size.stroke + 2 * Theme.space.xs
    implicitHeight: capsule ? Theme.size.capsuleButton : Theme.size.toolButton

    Accessible.role: Accessible.Separator

    Rectangle {
        anchors.centerIn: parent
        width: Theme.size.stroke
        height: Theme.size.toolbarSeparator
        color: Theme.glass.divider
    }
}
