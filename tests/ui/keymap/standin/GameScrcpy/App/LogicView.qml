import QtQuick

Item {
    id: view

    property var bench: null
    property var preview: null
    property string selectionText: ""
    property bool canUndo: false
    property bool canRedo: false
    property var toasts: []

    function openKey(id) {
        const index = view.bench.openKeyFile(id)
        if (index >= 0)
            view.bench.current = index
    }

    function undo() {}
    function redo() {}

    Connections {
        target: view.bench

        function onNotify(message, tone) {
            view.toasts = view.toasts.concat([{ message: message, tone: tone }])
        }
    }
}
