import QtQuick

QtObject {
    property string command
    property string target
    property bool enabled: Commands.isEnabled(command, target)
    property bool checked: false
    property string title: command
    property string icon: ""
    property string shortcut: command === "app.help" ? "F1" : ""

    function trigger() {
        return true
    }
}
