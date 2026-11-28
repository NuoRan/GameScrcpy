import QtQuick

Item {
    property var params: []
    property var editor: null
    signal edited(string key, string json)
}
