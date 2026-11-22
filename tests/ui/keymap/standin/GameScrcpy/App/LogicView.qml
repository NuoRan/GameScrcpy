import QtQuick

Item {
    property var bench: null
    property var preview: null
    property string selectionText: ""
    property bool canUndo: false
    property bool canRedo: false

    function undo() {}
    function redo() {}
}
