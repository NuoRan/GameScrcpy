pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

SettingRow {
    id: row

    property int fieldWidth: Theme.size.fieldWidth
    property var rates: [0, 30, 60, 90, 120, 144]
    readonly property int current: Number(value ?? 0)
    readonly property var options: rates.indexOf(current) >= 0 ? rates : rates.concat([current]).sort((a, b) => a - b)

    function textOf(rate: int): string {
        return rate === 0 ? qsTr("Follow phone") : qsTr("%1 fps").arg(rate)
    }

    path: "video.maxFps"
    globalText: textOf(Number(globalValue ?? 0))

    Select {
        id: select

        objectName: "frameRateSelect"
        Layout.preferredWidth: row.fieldWidth
        width: row.fieldWidth
        model: row.options.map(rate => row.textOf(rate))
        currentIndex: row.options.indexOf(row.current)
        Accessible.name: select.displayText !== "" ? select.displayText : row.title
        Accessible.description: row.title
        onActivated: index => row.commit(row.options[index])
    }
}
