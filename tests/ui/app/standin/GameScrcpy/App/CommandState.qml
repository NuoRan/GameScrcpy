import QtQuick

QtObject {
    objectName: command
    property string command
    property string target
    property bool enabled: Commands.isEnabled(command, target)
    property bool checked: false
    property string title: command
    property string icon: ""
    property string shortcut: command === "app.help" ? "F1" : ""
    property var calls: []

    function trigger() {
        calls = calls.concat([{ call: command, target: target }])
        return true
    }
}
