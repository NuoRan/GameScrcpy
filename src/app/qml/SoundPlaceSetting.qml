pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Controls
import GameScrcpy.App

SettingRow {
    id: row

    property var places: []
    property string phoneName
    readonly property string bothPath: "audio.phoneSound"
    readonly property bool bothOwn: deviceValues !== undefined && deviceValues[bothPath] !== undefined
    readonly property bool bothGlobal: AppSettings.values[bothPath] === true
    readonly property bool both: bothOwn ? deviceValues[bothPath] === true : bothGlobal
    readonly property var order: ["computer", "both", "phone"]
    readonly property var placeNames: ({ computer: qsTr("Computer"), both: qsTr("Computer and phone"), phone: qsTr("Phone") })
    readonly property string place: placeOf(value === true, both)

    function placeOf(sound: bool, alsoPhone: bool): string {
        return !sound ? "phone" : alsoPhone ? "both" : "computer"
    }

    function stateOf(option: string): var {
        return places.find(each => each.id === option) ?? { id: option, enabled: true, reason: "" }
    }

    function write(values: var): bool {
        return device === "" ? AppSettings.setValues(values) : AppSettings.setDeviceValues(device, values)
    }

    function choose(option: string) {
        if (option === place || !stateOf(option).enabled)
            return
        write({ [path]: option !== "phone", [bothPath]: option === "both" })
    }

    path: "audio.enabled"
    relatedPaths: [bothPath]
    title: qsTr("Where the sound plays")
    description: qsTr("The computer plays the phone's sound from Android 11; playing it on both from Android 13.")
    globalText: placeNames[placeOf(globalValue === true, bothGlobal)]
    overridden: ownValue || bothOwn
    note: {
        const scope = device === "" ? ""
                      : overridden ? qsTr("Set for this phone · global %1").arg(globalText)
                                   : qsTr("Follows global: %1").arg(globalText)
        return [scope, fact].filter(text => text !== "").join(" · ")
    }
    onResetRequested: AppSettings.resetDeviceValue(device, bothPath)

    SegmentedControl {
        objectName: "soundPlaceSegments"
        small: true
        model: row.order.map(option => {
            const state = row.stateOf(option)
            return { text: row.placeNames[option], enabled: state.enabled !== false, reason: state.reason ?? "" }
        })
        currentIndex: row.order.indexOf(row.place)
        Accessible.name: row.placeNames[row.place]
        Accessible.description: row.title
        onActivated: index => row.choose(row.order[index])
    }
}
