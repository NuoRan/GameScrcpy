import QtQuick

QtObject {
    property bool canUndo: false
    property bool canRedo: false
    property string selectedKind: ""
    property string selectedName: ""
    property int undone: 0
    property int redone: 0

    function undo() {
        undone += 1
    }

    function redo() {
        redone += 1
    }
}
