import QtQuick
import QtQuick.Layouts
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

SettingRow {
    id: row

    property var labels: ({})
    property int fieldWidth: Theme.size.selectWidth
    readonly property var choices: entry ? entry.choices : []

    globalText: labels[globalValue] ?? String(globalValue)

    Select {
        id: select

        Layout.preferredWidth: row.fieldWidth
        width: row.fieldWidth
        model: row.choices.map(name => row.labels[name] ?? name)
        currentIndex: row.choices.indexOf(row.value)
        Accessible.name: select.displayText !== "" ? select.displayText : row.title
        Accessible.description: row.title
        onActivated: index => row.commit(row.choices[index])
    }
}
