pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Controls
import GameScrcpy.App

SettingRow {
    id: row

    property var displays: []
    readonly property int chosen: Number(value ?? 0)
    readonly property var choices: {
        const known = [0].concat(displays.map(display => Number(display.id)).filter(id => id !== 0))
        return known.indexOf(chosen) >= 0 ? known : known.concat([chosen])
    }

    function titleOf(id: int): string {
        if (id === 0)
            return qsTr("Main display")
        const found = displays.find(display => Number(display.id) === id) ?? null
        if (found === null)
            return displays.length > 0 ? qsTr("Display %1 (not on this phone now)").arg(id) : qsTr("Display %1").arg(id)
        return qsTr("Display %1 · %2 × %3").arg(id).arg(Math.max(found.width, found.height))
                                                    .arg(Math.min(found.width, found.height))
    }

    globalText: titleOf(Number(globalValue ?? 0))

    Select {
        id: select

        objectName: "videoDisplaySelect"
        model: row.choices.map(id => row.titleOf(id))
        currentIndex: row.choices.indexOf(row.chosen)
        Accessible.name: select.displayText !== "" ? select.displayText : row.title
        Accessible.description: row.title
        onActivated: index => row.commit(row.choices[index])
    }
}
