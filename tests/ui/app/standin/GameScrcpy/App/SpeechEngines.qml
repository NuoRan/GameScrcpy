pragma Singleton

import QtQuick

QtObject {
    property var engines: []
    property var calls: []

    signal voicesLoaded(string engine, var voices, string problem)

    function loadVoices(engine) {
        calls = calls.concat([{ call: "loadVoices", engine: engine }])
    }

    function preview() {
        calls = calls.concat([{ call: "preview" }])
    }
}
