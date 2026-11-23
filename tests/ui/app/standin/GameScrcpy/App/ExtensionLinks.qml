pragma Singleton

import QtQuick

QtObject {
    property bool portable: false
    property string registration: ""
    property var calls: []

    function registerLinks() {
        calls = calls.concat([{ call: "registerLinks" }])
    }

    function unregisterLinks() {
        calls = calls.concat([{ call: "unregisterLinks" }])
    }
}
