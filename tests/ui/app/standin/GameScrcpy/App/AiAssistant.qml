pragma Singleton

import QtQuick

QtObject {
    property string service: "openai"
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

    function traits(model) {
        return ({})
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
}
