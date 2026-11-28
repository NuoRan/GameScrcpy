pragma Singleton

import QtQuick

QtObject {
    property var calls: []
    property bool discovering: false
    property var nearby: []
    property string pendingAddress: ""
    property string connectedAddress: ""
    property string problem: ""
    property string problemCode: ""
    property string action: ""
    property string detail: ""
    property string pairingAddress: ""
    property string pairedAddress: ""
    property string pairProblem: ""
    property string pairProblemCode: ""
    property string pairAction: ""
    property string pairDetail: ""
    property string qrText: ""
    property int qrSize: 0
    property string qrPath: ""
    property string qrProblem: ""
    property string networkPhone: ""
    property string networkAddress: ""
    property string networkState: ""
    property string networkDetail: ""
    property NearbyPhones nearbyPhones: NearbyPhones {}

    signal pairingChanged

    function record(call) {
        calls = calls.concat([call])
    }

    function connectTo(address) {
        record("connectTo")
        pendingAddress = address
    }

    function cancel() {
        record("cancel")
        pendingAddress = ""
    }

    function pair(address, code) {
        record("pair")
        pairingAddress = address
    }

    function cancelPairing() {
        record("cancelPairing")
        pairingAddress = ""
    }

    function showQrCode() {
        record("showQrCode")
        qrText = "WIFI:T:ADB;S:standin;P:standin;;"
        qrSize = 21
    }

    function hideQrCode() {
        record("hideQrCode")
        qrText = ""
        qrSize = 0
    }

    function stopNetworkSearch() {
        record("stopNetworkSearch")
        networkState = ""
    }

    function looksLikeAddress(address) {
        return /^\d+\.\d+\.\d+\.\d+:\d+$/.test(address.trim())
    }

    function clearProblem() {
        problem = ""
    }

    function clearPairProblem() {
        pairProblem = ""
    }
}
