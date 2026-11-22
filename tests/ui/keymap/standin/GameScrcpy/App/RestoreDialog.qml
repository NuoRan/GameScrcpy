import QtQuick

QtObject {
    property string profileName: ""
    property string extensionName: ""

    signal accepted()

    function open() {}
    function close() {}
}
