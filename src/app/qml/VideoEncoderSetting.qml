import QtQuick
import GameScrcpy.Controls
import GameScrcpy.App

SettingRow {
    id: row

    readonly property string chosen: String(value ?? "")
    readonly property var phone: SettingsCatalog.device === "" ? ({})
                                                            : DeviceManager.phoneDetails(SettingsCatalog.device)
    readonly property var codecOverride: deviceValues !== undefined ? deviceValues["video.codec"] : undefined
    readonly property string codecName: {
        const codec = String(codecOverride ?? AppSettings.values["video.codec"] ?? "h264")
        return codec === "h265" ? "H.265" : codec === "av1" ? "AV1" : "H.264"
    }
    readonly property var listed: (phone.encoders ?? []).filter(entry => entry.codec === codecName)
    readonly property var names: listed.map(entry => String(entry.name))
    readonly property var choices: [""].concat(names.indexOf(chosen) >= 0 || chosen === "" ? names
                                                                                        : names.concat([chosen]))

    function titleOf(name: string): string {
        if (name === "")
            return qsTr("Automatic")
        const found = listed.find(entry => String(entry.name) === name) ?? null
        if (found === null)
            return qsTr("%1 is not an encoder of this phone").arg(name)
        return found.hardware === true ? qsTr("%1 (hardware)").arg(name) : qsTr("%1 (software)").arg(name)
    }

    globalText: titleOf(String(globalValue ?? ""))

    Select {
        id: encoders

        objectName: "videoEncoderSelect"
        model: row.choices.map(name => row.titleOf(name))
        currentIndex: row.choices.indexOf(row.chosen)
        Accessible.name: encoders.displayText !== "" ? encoders.displayText : row.title
        Accessible.description: row.title
        onActivated: index => row.commit(row.choices[index])
    }
}
