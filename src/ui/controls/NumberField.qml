import QtQuick
import GameScrcpy.Theme

TextFieldBase {
    id: control

    property NumberScale numbers: NumberScale {}
    property real value
    property string unit
    property bool automatic: false
    property string word
    property bool clampInput: false
    property bool typed: false
    property bool replaced: false

    readonly property string shownText: word !== "" ? word : numbers.text(value)

    signal submitted(real value)

    function syncText() {
        if (text !== control.shownText)
            text = control.shownText
    }

    function revert() {
        control.typed = false
        control.replaced = false
        errorText = ""
        control.syncText()
    }

    function rangeText(): string {
        const low = numbers.text(numbers.minimum)
        const high = numbers.text(numbers.maximum)
        if (low !== "" && high !== "")
            return unit === "" ? qsTr("Enter %1 to %2").arg(low).arg(high)
                               : qsTr("Enter %1 to %2 %3").arg(low).arg(high).arg(unit)
        if (low !== "")
            return qsTr("Enter %1 or more").arg(low)
        if (high !== "")
            return qsTr("Enter %1 or less").arg(high)
        return qsTr("Enter a number")
    }

    function submit() {
        if (control.replaced) {
            revert()
            return
        }
        if (text === shownText || text.trim() === "") {
            revert()
            return
        }
        const number = numbers.parse(text)
        const wanted = control.clampInput && !Number.isNaN(number)
                       ? numbers.bounded(number, numbers.minimum, numbers.maximum) : number
        if (Number.isNaN(wanted) || !numbers.accepts(wanted)) {
            if (control.clampInput)
                revert()
            errorText = rangeText()
            return
        }
        revert()
        if (wanted !== value || word !== "")
            submitted(wanted)
    }

    function nudge(direction: int) {
        const next = numbers.stepped(value, direction)
        revert()
        if (next !== value || word !== "")
            submitted(next)
    }

    implicitWidth: Theme.size.numberField
    suffix: word !== "" ? "" : unit
    horizontalAlignment: TextInput.AlignLeft
    inputMethodHints: Qt.ImhFormattedNumbersOnly
    font: control.dense ? Theme.type.small.figures : Theme.type.text13.figures
    color: automatic && !activeFocus ? Theme.colors.textSecondary : Theme.colors.textPrimary
    Component.onCompleted: control.syncText()
    onShownTextChanged: {
        if (!control.activeFocus || !control.typed) {
            control.replaced = false
            control.syncText()
            return
        }
        control.replaced = true
    }
    onTextEdited: control.typed = true
    onEditingFinished: submit()
    onActiveFocusChanged: {
        if (activeFocus) {
            if (word !== "") {
                control.typed = true
                if (text !== "")
                    text = ""
            }
            return
        }
        control.typed = false
        if (control.replaced) {
            control.replaced = false
            control.syncText()
        }
        if (text.trim() === "")
            revert()
    }
    Keys.onEscapePressed: event => {
        event.accepted = text !== shownText || errorText !== ""
        revert()
    }
    Keys.onUpPressed: nudge(1)
    Keys.onDownPressed: nudge(-1)

    WheelHandler {
        enabled: control.activeFocus
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        onWheel: event => control.nudge(event.angleDelta.y > 0 ? 1 : -1)
    }
}
