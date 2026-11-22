import QtQuick

QtObject {
    signal confirmed(string kind, string source, string name)

    function ask(kind, source, name) {}
}
