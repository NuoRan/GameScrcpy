import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

SettingRow {
    id: row

    readonly property int maxLength: entry && entry.maxLength > 0 ? entry.maxLength : 4096

    onValueChanged: field.errorText = ""
    onDeviceChanged: field.errorText = ""

    function textOf(stored: var): string {
        return stored === undefined ? "" : String(stored)
    }

    function submit(entered: string) {
        if (entered === textOf(value))
            return
        if (!commit(entered))
            field.errorText = qsTr("Could not save this text")
    }

    TextField {
        id: field

        implicitWidth: Theme.size.fieldWidth
        maximumLength: row.maxLength
        value: row.textOf(row.value)
        Accessible.name: row.title
        onEdited: entered => row.submit(entered)
        Keys.onEscapePressed: field.revert()
    }
}
