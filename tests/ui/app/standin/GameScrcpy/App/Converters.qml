pragma Singleton

import QtQuick

QtObject {
    property var calls: []
    property var converters: []
    property bool busy: false

    signal imported(int ticket, var result)
    signal exported(int ticket, bool ok, string message)

    function importFilters(format, own) {
        return [own]
    }

    function filterConverter(format, index) {
        return ""
    }

    function accepts(format, url) {
        return false
    }

    function importerFor(format, url, chosen) {
        return ""
    }

    function importProfiles(files, chosen) {
        calls = calls.concat([{ call: "importProfiles", files: files, chosen: chosen }])
        return calls.length
    }

    function exportTo(key, source, target) {
        calls = calls.concat([{ call: "exportTo", key: key, source: source, target: target }])
        return calls.length
    }
}
