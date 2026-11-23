import QtQuick

Item {
    id: dialog

    property string purpose
    signal finished(bool ok, string message)

    function start(converter: string, id: string, name: string) {
    }
}
