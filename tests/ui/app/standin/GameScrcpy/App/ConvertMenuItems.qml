import QtQuick
import GameScrcpy.App

Item {
    property var menu
    property string format
    property Item before
    property bool shown: false
    readonly property var choices: Converters.converters.filter(entry => entry.from === format)

    signal picked(var converter)
}
