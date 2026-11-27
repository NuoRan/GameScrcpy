pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme

FocusScope {
    id: control

    property int length: 6
    property alias text: input.text
    property string description
    readonly property bool complete: input.length === length

    signal completed(string code)

    readonly property real groupGap: Theme.space.md
    readonly property int half: Math.ceil(length / 2)

    implicitWidth: length * Theme.size.codeCellWidth + (length - 1) * Theme.space.sm + groupGap
    implicitHeight: Theme.size.codeCellHeight
    activeFocusOnTab: true
    opacity: enabled ? 1 : Theme.disabledOpacity
    Accessible.role: Accessible.EditableText
    Accessible.name: control.description
    Accessible.description: input.text

    TextInput {
        id: input

        anchors.fill: parent
        opacity: 0
        focus: true
        maximumLength: control.length
        inputMethodHints: Qt.ImhDigitsOnly
        Accessible.ignored: true

        onTextEdited: {
            const digits = input.text.replace(/[^0-9]/g, "").slice(0, control.length)
            if (digits !== input.text)
                input.text = digits
            if (input.length === control.length)
                control.completed(input.text)
        }
        onCursorPositionChanged: input.cursorPosition = input.length
    }

    Repeater {
        model: control.length

        delegate: FieldFrame {
            id: cell

            required property int index

            x: index * (Theme.size.codeCellWidth + Theme.space.sm) + (index >= control.half ? control.groupGap : 0)
            width: Theme.size.codeCellWidth
            height: Theme.size.codeCellHeight
            focused: input.activeFocus && index === Math.min(input.length, control.length - 1)

            Text {
                anchors.centerIn: parent
                textFormat: Text.PlainText
                text: input.text.charAt(cell.index)
                color: Theme.colors.textPrimary
                font: Theme.type.title.figures
            }
        }
    }
}
