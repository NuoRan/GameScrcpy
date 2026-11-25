import QtQuick
import GameScrcpy.Theme

Rectangle {
    property bool systemBackdrop: false

    color: systemBackdrop ? "transparent" : Theme.glass.frame
}
