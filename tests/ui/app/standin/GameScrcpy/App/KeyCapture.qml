import QtQuick

Item {
    property bool recordsEscape: false
    property bool recordsMouse: false

    signal captured(string keys)
    signal cancelled()
    signal cleared()
}
