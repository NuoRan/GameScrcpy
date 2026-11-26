import QtQuick

QtObject {
    property var drafts: []
    property var lastChange: ({})

    function undoChange(undoId) {
        return ""
    }

    function clearLastChange() {
        lastChange = ({})
    }
    readonly property int count: drafts.length

    function fileDiff(target, path) {
        return ""
    }

    function apply(target) {
        return ""
    }

    function discard(target) {}

    function refresh() {}
}
