import QtQuick

ListModel {
    property bool discovering: false
    property string problem: ""
    property string problemDetail: ""
    property var calls: []

    function connectPhone(address) {
        calls = calls.concat([{ call: "connectPhone", address: address }])
    }

    function pair(address, code) {
        calls = calls.concat([{ call: "pair", address: address, code: code }])
    }
}
