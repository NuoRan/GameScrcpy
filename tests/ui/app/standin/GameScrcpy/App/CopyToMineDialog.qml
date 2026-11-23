import QtQuick

Item {
    signal confirmed(string kind, string source, string sourceName)

    function ask(kind: string, source: string, name: string) {
    }
}
