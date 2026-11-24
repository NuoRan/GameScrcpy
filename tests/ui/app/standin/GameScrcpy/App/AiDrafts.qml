import QtQuick

QtObject {
    property var drafts: []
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
