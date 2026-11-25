pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Controls
import GameScrcpy.App

SettingRow {
    id: row

    readonly property var phones: DeviceManager.phoneDetails(device)
    readonly property var listed: phones.displays ?? []
    readonly property var ids: {
        const known = [0].concat(listed.map(display => Number(display.id)).filter(id => id !== 0))
        const chosen = Number(value ?? 0)
        return known.indexOf(chosen) >= 0 ? known : known.concat([chosen])
    }

    function titleOf(id: int): string {
        if (id === 0)
            return qsTr("Main display")
        const found = listed.find(display => Number(display.id) === id) ?? null
        if (found === null)
            return qsTr("Display %1 (not on this phone now)").arg(id)
        const longSide = Math.max(Number(found.width), Number(found.height))
        const shortSide = Math.min(Number(found.width), Number(found.height))
        return qsTr("Display %1 · %2 × %3").arg(id).arg(longSide).arg(shortSide)
    }

    globalText: titleOf(Number(globalValue ?? 0))
    fact: device === "" ? "" : DeviceManager.videoProblem(device)

    Select {
        id: displays

        objectName: "videoDisplaySelect"
        model: row.ids.map(id => ({ text: row.titleOf(id), value: id }))
        textRole: "text"
        valueRole: "value"
        currentIndex: Math.max(0, row.ids.indexOf(Number(row.value ?? 0)))
        Accessible.name: displays.displayText !== "" ? displays.displayText : row.title
        Accessible.description: row.title
        onActivated: index => row.commit(row.ids[index])
    }
}