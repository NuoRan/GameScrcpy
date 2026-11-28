import QtQuick

Item {
    property string tourKey: ""
    property string title: ""
    property var settings: null
    property var steps: []
    property bool startWhen: false
    property bool advance: false
    property int step: -1
    property bool running: false

    signal started()

    function start() {}
    function restart() {}
    function cancel() {}
    function findItem(item, name) { return null }
}
