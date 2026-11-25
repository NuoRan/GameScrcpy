import QtQuick
import GameScrcpy.Theme

Rectangle {
    property bool systemBackdrop: false

    color: systemBackdrop ? Theme.glass.frameTint : Theme.glass.frame
}
