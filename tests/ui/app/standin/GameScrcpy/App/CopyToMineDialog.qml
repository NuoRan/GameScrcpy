import QtQuick

Item {
    id: dialog

    property string kind
    property string source
    property string sourceName
    property bool nameEditable: false
    property bool opened: false

    signal confirmed(string kind, string source, string name)

    objectName: "copyToMineDialog"
    visible: false

    function ask(kind: string, source: string, name: string) {
        dialog.kind = kind
        dialog.source = source
        dialog.sourceName = name
        dialog.opened = true
        dialog.visible = true
    }

    function close() {
        dialog.opened = false
        dialog.visible = false
    }
}
