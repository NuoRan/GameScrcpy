import QtQuick
import GameScrcpy.Theme

Rectangle {
    property bool systemBackdrop: false

    color: !systemBackdrop ? Theme.glass.frame : Window.active ? "transparent" : Theme.glass.frameTint
}
