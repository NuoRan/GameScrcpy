import QtQuick

Item {
    required property var fields
    required property bool first
    required property bool last
    required property bool separated
    property var editor: null
    property string keyId: ""
    property bool compact: false
    property string refused: ""
}
