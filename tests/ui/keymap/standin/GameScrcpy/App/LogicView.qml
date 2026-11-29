import QtQuick

Item {
    property var bench: null
    property var preview: null
    property string selectionText: ""
    property bool canUndo: false
    property bool canRedo: false
    property var toasts: []

    function openKey(id) {
        const index = bench.openKeyFile(id)
        if (index >= 0)
            bench.current = index
    }

    function undo() {}
    function redo() {}

    Connections {
        target: bench

        function onNotify(message, tone) {
            toasts = toasts.concat([{ message: message, tone: tone }])
        }
    }
}
