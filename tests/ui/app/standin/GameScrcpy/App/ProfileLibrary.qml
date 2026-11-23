pragma Singleton

import QtQuick

QtObject {
    property var entries: []
    property var allTemplates: []
    property var calls: []
    property var usage: ({})

    function templates() {
        return allTemplates
    }

    function createFromTemplate(template, name, game, portrait) {
        calls = calls.concat([{ call: "createFromTemplate", template: template, name: name, game: game,
                                portrait: portrait }])
        return "made"
    }

    function setApp(id, app) {
        calls = calls.concat([{ call: "setApp", id: id, app: app }])
    }
}
