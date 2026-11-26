import QtQuick
import GameScrcpy.Controls
import GameScrcpy.App

SettingsRow {
    id: row

    required property string path
    readonly property bool extension: path.startsWith("ext:")
    readonly property var entry: SettingsCatalog.entries[path]
    property string scopeDevice: SettingsCatalog.device
    readonly property string device: scopeDevice
    readonly property var deviceValues: device === "" ? undefined
                                        : extension ? ExtensionHost.overrides[device] : AppSettings.overrides[device]
    readonly property var globalValue: extension ? ExtensionHost.values[path] : AppSettings.values[path]
    property string globalText: globalValue === undefined ? "" : String(globalValue)
    readonly property bool ownValue: deviceValues !== undefined && deviceValues[path] !== undefined
    readonly property var value: ownValue ? deviceValues[path] : globalValue
    property var relatedPaths: []
    property bool searched: true
    readonly property bool searching: searched && SettingsCatalog.searching
    readonly property bool matched: (!searching || SettingsCatalog.hits[path] === true
                                     || relatedPaths.some(other => SettingsCatalog.hits[other] === true))
                                    && (device === "" || (entry?.perDevice ?? false))
    readonly property bool changed: device === "" ? entry !== undefined && value !== undefined && value !== entry.defaultValue
                                                  : ownValue
    property string fact

    function commit(next: var): bool {
        if (next === value)
            return true
        if (extension)
            return device === "" ? ExtensionHost.setValue(path, next) : ExtensionHost.setDeviceValue(device, path, next)
        return device === "" ? AppSettings.setValue(path, next) : AppSettings.setDeviceValue(device, path, next)
    }

    function forget() {
        if (extension)
            ExtensionHost.resetDeviceValue(device, path)
        else
            AppSettings.resetDeviceValue(device, path)
    }

    function restore() {
        if (device === "")
            commit(entry.defaultValue)
        else
            forget()
    }

    width: parent ? parent.width : implicitWidth
    property bool shown: true
    visible: matched && shown
    title: entry ? entry.title : path
    description: entry ? entry.description : ""
    note: {
        const scope = device === "" ? ""
                      : ownValue ? qsTr("Set for this phone · global %1").arg(globalText)
                                 : qsTr("Follows global: %1").arg(globalText)
        return [scope, fact].filter(text => text !== "").join(" · ")
    }
    overridden: ownValue
    resetText: qsTr("Back to global")
    phoneMarks: {
        if (device !== "")
            return []
        const own = DeviceManager.deviceOverrides[path] ?? []
        if (own.length === 0)
            return []
        return [{ deviceId: own[0].deviceId, name: own[0].name,
                  text: own.length === 1 ? qsTr("%1 set its own").arg(own[0].name)
                                         : qsTr("%n phones set their own", "", own.length) }]
    }
    onMarkActivated: mark => PhoneSettings.open(mark.deviceId, mark.name, "")
    highlight: searching ? SettingsCatalog.query : ""
    onResetRequested: forget()
}
