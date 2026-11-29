import QtQuick
import GameScrcpy.Theme

Text {
    id: label

    property TextStyle face: Theme.type.monoKey
    readonly property bool grave: label.text === "`"

    textFormat: Text.PlainText
    color: Theme.colors.keyHintInk
    style: Text.Outline
    styleColor: Theme.colors.keyHintHalo
    font: label.grave ? Theme.type.hintTall.font : label.face.font
    transform: Translate {
        y: label.grave ? Theme.hint.graveDrop : 0
    }
}
