import QtQuick

TextFieldBase {
    id: control

    property string value
    readonly property string shownText: value
    property bool typed: false
    property bool replaced: false

    signal edited(string text)

    function revert() {
        typed = false
        replaced = false
        errorText = ""
        text = shownText
    }

    function submit() {
        const entered = text
        typed = false
        if (control.replaced) {
            control.replaced = false
            control.text = control.shownText
            return
        }
        if (entered !== control.shownText)
            control.edited(entered)
    }

    Component.onCompleted: {
        if (control.shownText !== "")
            control.text = control.shownText
    }
    onTextEdited: typed = true
    onEditingFinished: submit()
    onActiveFocusChanged: {
        if (control.activeFocus)
            return
        control.typed = false
        if (control.replaced) {
            control.replaced = false
            control.text = control.shownText
        }
    }

    Connections {
        target: control

        function onShownTextChanged() {
            if (!control.activeFocus || !control.typed) {
                control.replaced = false
                control.text = control.shownText
            } else {
                control.replaced = true
            }
        }
    }
}
