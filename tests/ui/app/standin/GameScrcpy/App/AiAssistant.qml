pragma Singleton

import QtQuick

QtObject {
    property string service: "openai"
    property string host: "api.openai.com"
    property string providerId: ""
    property string providerTitle: ""
    property bool providerMissing: false
    property var providers: []
    property bool hasKey: false
    property string keyProblem: ""
    property string defaultAddress: ""
    property var models: []
    property var modelNames: ({})
    property string modelsState: ""
    property string modelsProblem: ""
    property string testState: ""
    property string testMessage: ""
    property bool ready: false
    property var calls: []
    property bool windowOnTop: false
    property bool separateWindow: false
    property bool readTools: true
    property bool askBeforeChanges: true
    property bool phoneTools: false
    property bool explanationWanted: false
    property string missing: ""
    property string missingHere: ""
    property var defaultChoice: ({ model: "", think: false, effort: "", longContext: false })

    signal setupChanged()
    signal settingsWanted()
    signal modelsChanged()

    onWindowOnTopChanged: setupChanged()

    function traits(model) {
        return ({})
    }

    function setWindowOnTop(on) {
        windowOnTop = on
        calls = calls.concat([{ call: "windowOnTop", on: on }])
        return true
    }

    function acknowledgeExplanation(remember) {
        explanationWanted = false
        calls = calls.concat([{ call: "acknowledgeExplanation", remember: remember }])
    }

    function openSettings() {
        calls = calls.concat([{ call: "openSettings" }])
    }

    function saveKey(key) {
        calls = calls.concat([{ call: "saveKey" }])
        return true
    }

    function forgetKey() {
        calls = calls.concat([{ call: "forgetKey" }])
    }

    function chooseProvider(id) {
        providerId = id
        calls = calls.concat([{ call: "chooseProvider", id: id }])
    }

    function fetchModels() {
        calls = calls.concat([{ call: "fetchModels" }])
    }

    function testConnection() {
        calls = calls.concat([{ call: "testConnection" }])
    }

    function makeDefault(choice) {
        calls = calls.concat([{ call: "makeDefault" }])
    }
}
