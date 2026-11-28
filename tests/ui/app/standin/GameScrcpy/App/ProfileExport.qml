pragma Singleton

import QtQuick

QtObject {
    property var calls: []

    signal exported(bool ok, string message)

    function choices(id) {
        return []
    }

    function exportAs(id, format, target, withLogic, withVision) {
        calls = calls.concat([{ call: "exportAs", id: id, format: format, target: target }])
        return { ok: true, ticket: calls.length, problem: "" }
    }
}
