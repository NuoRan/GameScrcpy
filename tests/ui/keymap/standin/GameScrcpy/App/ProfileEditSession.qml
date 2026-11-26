import QtQuick

QtObject {
    property string profileId: ""
    property string profileName: ""
    property var editor: null
    property bool dirty: false

    function save() {
        return true
    }

    function discard() {}
}
